// MOV en MP4 : lit les vidéos MOV et les convertit en MP4, hors connexion.
// L'interface est une page locale affichée dans une fenêtre Edge sans barre d'adresse.
package main

import (
	"context"
	"crypto/rand"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strconv"
	"sync"
	"time"
)

//go:embed ui.html
var page []byte

func ffmpegPath() string {
	if p := os.Getenv("MOVMP4_FFMPEG"); p != "" {
		return p
	}
	name := "ffmpeg"
	if runtime.GOOS == "windows" {
		name = "ffmpeg.exe"
	}
	exe, _ := os.Executable()
	return filepath.Join(filepath.Dir(exe), name)
}

type Item struct {
	ID       int     `json:"id"`
	Name     string  `json:"name"`
	Duration float64 `json:"duration"`
	Direct   bool    `json:"direct"`
	State    string  `json:"state"` // pret, attente, encours, fini, erreur
	Progress float64 `json:"progress"`
	Out      string  `json:"out"`
	Error    string  `json:"error"`
	path     string
	info     Info
	cancel   context.CancelFunc
}

type App struct {
	mu      sync.Mutex
	items   []*Item
	next    int
	working bool
	subs    map[chan struct{}]bool
	left    time.Time // moment où la dernière fenêtre s'est fermée
}

// changed prévient les fenêtres ; mu doit être tenu.
func (a *App) changed() {
	for c := range a.subs {
		select {
		case c <- struct{}{}:
		default:
		}
	}
}

func (a *App) find(id int) *Item {
	for _, it := range a.items {
		if it.ID == id {
			return it
		}
	}
	return nil
}

func (a *App) add(paths []string) {
	for _, p := range paths {
		p, err := filepath.Abs(p)
		if err != nil {
			continue
		}
		a.mu.Lock()
		dup := false
		for _, it := range a.items {
			dup = dup || it.path == p
		}
		a.mu.Unlock()
		if dup {
			continue
		}
		in, err := probe(p)
		it := &Item{Name: filepath.Base(p), path: p, info: in, Duration: in.Duration, Direct: in.direct(), State: "pret"}
		if err != nil {
			it.State, it.Error = "erreur", err.Error()
		}
		a.mu.Lock()
		a.next++
		it.ID = a.next
		a.items = append(a.items, it)
		a.changed()
		a.mu.Unlock()
	}
}

// work convertit les vidéos en attente, une par une.
func (a *App) work() {
	for {
		a.mu.Lock()
		var it *Item
		for _, x := range a.items {
			if x.State == "attente" {
				it = x
				break
			}
		}
		if it == nil {
			a.working = false
			a.mu.Unlock()
			return
		}
		ctx, cancel := context.WithCancel(context.Background())
		it.State, it.Progress, it.cancel = "encours", 0, cancel
		a.changed()
		a.mu.Unlock()

		out, err := convert(ctx, it.path, it.info, func(p float64) {
			a.mu.Lock()
			it.Progress = p
			a.changed()
			a.mu.Unlock()
		})
		a.mu.Lock()
		switch {
		case ctx.Err() != nil && err != nil:
			it.State = "pret"
		case err != nil:
			it.State, it.Error = "erreur", err.Error()
		default:
			it.State, it.Out = "fini", out
		}
		it.cancel = nil
		cancel()
		a.changed()
		a.mu.Unlock()
	}
}

func (a *App) queue(id int) {
	a.mu.Lock()
	defer a.mu.Unlock()
	for _, it := range a.items {
		if it.info.Video == "" || it.State == "attente" || it.State == "encours" {
			continue
		}
		if it.ID == id || (id == 0 && it.State == "pret") {
			it.State, it.Error = "attente", ""
		}
	}
	if !a.working {
		a.working = true
		go a.work()
	}
	a.changed()
}

func (a *App) stop(id int) {
	a.mu.Lock()
	defer a.mu.Unlock()
	if it := a.find(id); it != nil {
		if it.State == "attente" {
			it.State = "pret"
		} else if it.cancel != nil {
			it.cancel()
		}
		a.changed()
	}
}

func (a *App) remove(id int) {
	a.mu.Lock()
	defer a.mu.Unlock()
	for i, it := range a.items {
		if it.ID == id && it.State != "encours" {
			a.items = append(a.items[:i:i], a.items[i+1:]...)
			a.changed()
			return
		}
	}
}

func (a *App) events(w http.ResponseWriter, r *http.Request) {
	c := make(chan struct{}, 1)
	c <- struct{}{}
	a.mu.Lock()
	a.subs[c] = true
	a.mu.Unlock()
	defer func() {
		a.mu.Lock()
		delete(a.subs, c)
		a.left = time.Now()
		a.mu.Unlock()
	}()
	w.Header().Set("Content-Type", "text/event-stream")
	for {
		select {
		case <-r.Context().Done():
			return
		case <-c:
			a.mu.Lock()
			b, _ := json.Marshal(a.items)
			a.mu.Unlock()
			fmt.Fprintf(w, "data: %s\n\n", b)
			w.(http.Flusher).Flush()
			time.Sleep(100 * time.Millisecond)
		}
	}
}

func (a *App) media(w http.ResponseWriter, r *http.Request) {
	id, _ := strconv.Atoi(r.FormValue("id"))
	a.mu.Lock()
	it := a.find(id)
	a.mu.Unlock()
	if it == nil {
		http.NotFound(w, r)
		return
	}
	if r.FormValue("live") == "" {
		w.Header().Set("Content-Type", "video/mp4")
		http.ServeFile(w, r, it.path)
		return
	}
	start, _ := strconv.ParseFloat(r.FormValue("t"), 64)
	webm := r.FormValue("live") == "webm"
	w.Header().Set("Cache-Control", "no-store")
	w.Header().Set("Content-Type", "video/mp4")
	if webm {
		w.Header().Set("Content-Type", "video/webm")
	}
	cmd := exec.CommandContext(r.Context(), ffmpegPath(), streamArgs(it.path, start, it.info, webm)...)
	hide(cmd)
	cmd.Stdout = w
	cmd.Run()
}

func (a *App) handler(prefix string) http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("GET "+prefix, func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		w.Write(page)
	})
	mux.HandleFunc("GET "+prefix+"events", a.events)
	mux.HandleFunc("GET "+prefix+"media", a.media)
	act := func(name string, f func(id int)) {
		mux.HandleFunc("POST "+prefix+name, func(w http.ResponseWriter, r *http.Request) {
			id, _ := strconv.Atoi(r.FormValue("id"))
			f(id)
		})
	}
	act("open", func(int) { a.add(pickFiles()) })
	act("convert", a.queue)
	act("cancel", a.stop)
	act("remove", a.remove)
	act("reveal", func(id int) {
		a.mu.Lock()
		it := a.find(id)
		out := ""
		if it != nil {
			out = it.Out
		}
		a.mu.Unlock()
		if out != "" {
			reveal(out)
		}
	})
	return mux
}

func main() {
	l, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		fatal("Impossible de démarrer : " + err.Error())
		return
	}
	// Jeton secret : aucun site web ne peut deviner l'adresse de l'application.
	b := make([]byte, 16)
	rand.Read(b)
	prefix := "/" + hex.EncodeToString(b) + "/"
	a := &App{items: []*Item{}, subs: map[chan struct{}]bool{}}
	go http.Serve(l, a.handler(prefix))
	go a.add(os.Args[1:])
	url := "http://" + l.Addr().String() + prefix
	if os.Getenv("MOVMP4_TEST") != "" {
		fmt.Println(url)
	} else if err := openWindow(url); err != nil {
		fatal("Impossible d'ouvrir la fenêtre : " + err.Error())
		return
	}
	// Quitter quelques secondes après la fermeture de la fenêtre.
	for {
		time.Sleep(time.Second)
		a.mu.Lock()
		if len(a.subs) == 0 && !a.left.IsZero() && time.Since(a.left) > 4*time.Second {
			for _, it := range a.items {
				if it.State == "attente" {
					it.State = "pret"
				}
				if it.cancel != nil {
					it.cancel()
				}
			}
			for i := 0; a.working && i < 50; i++ { // laisse effacer le fichier partiel
				a.mu.Unlock()
				time.Sleep(100 * time.Millisecond)
				a.mu.Lock()
			}
			return
		}
		a.mu.Unlock()
	}
}
