// JB ChordPilot - By JB Praise
// Guide de progressions en direct : serveur local + interface web dans une fenêtre Windows.
package main

import (
	"crypto/rand"
	"embed"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"

	qrcode "github.com/skip2/go-qrcode"
)

const appName = "JB ChordPilot"
const fileExt = ".jbpilot"
const maxFile = 8 << 20

//go:embed web
var webFS embed.FS

// heure de réception de chaque note, pour écrire le rythme avec précision
var started = time.Now()

// ---- diffusion d'événements (SSE)

type hub struct {
	mu   sync.Mutex
	subs map[chan string]bool
	last string // dernier état, envoyé aux nouveaux arrivants
}

func newHub() *hub { return &hub{subs: map[chan string]bool{}} }

func (h *hub) count() int { h.mu.Lock(); defer h.mu.Unlock(); return len(h.subs) }

// send n'attend jamais : un membre trop lent est déconnecté, son écran se reconnecte seul et reçoit l'état complet.
func (h *hub) send(m string, keep bool) {
	h.mu.Lock()
	defer h.mu.Unlock()
	if keep {
		h.last = m
	}
	for c := range h.subs {
		select {
		case c <- m:
		default:
			delete(h.subs, c)
			close(c)
		}
	}
}

func (h *hub) serve(w http.ResponseWriter, r *http.Request, changed func()) {
	fl, ok := w.(http.Flusher)
	if !ok {
		http.Error(w, "flux impossible", 500)
		return
	}
	w.Header().Set("Content-Type", "text/event-stream")
	w.Header().Set("Cache-Control", "no-store")
	c := make(chan string, 256)
	h.mu.Lock()
	h.subs[c] = true
	first := h.last
	h.mu.Unlock()
	changed()
	defer func() {
		h.mu.Lock()
		if h.subs[c] {
			delete(h.subs, c)
			close(c)
		}
		h.mu.Unlock()
		changed()
	}()
	rc := http.NewResponseController(w)
	write := func(s string) bool {
		rc.SetWriteDeadline(time.Now().Add(5 * time.Second)) // téléphone parti : on libère la place
		_, err := io.WriteString(w, s)
		fl.Flush()
		return err == nil
	}
	if !write("retry: 1000\n\n") {
		return
	}
	if first != "" && !write("data: "+first+"\n\n") {
		return
	}
	t := time.NewTicker(4 * time.Second)
	defer t.Stop()
	for {
		select {
		case <-r.Context().Done():
			return
		case m, ok := <-c:
			if !ok || !write("data: "+m+"\n\n") {
				return
			}
		case <-t.C:
			if !write("data: {\"t\":\"ping\"}\n\n") {
				return
			}
		}
	}
}

func ev(t string, v any) string {
	b, _ := json.Marshal(map[string]any{"t": t, "v": v})
	return string(b)
}

// ---- application

type app struct {
	dir     string
	docs    string
	token   string
	code    string
	ui      *hub
	team    *hub
	mu      sync.Mutex
	saveMu  sync.Mutex
	teamSrv *http.Server
	teamURL []string
	pending []string // contenu des fichiers à ouvrir
	midi    midiState
	lic     *licence
}

type midiState struct {
	In   []string `json:"in"`
	Busy []string `json:"busy"`
	Outs []string `json:"outs"`
	Out  string   `json:"out"`
}

func (a *app) setMidi(s midiState) {
	a.mu.Lock()
	a.midi = s
	a.mu.Unlock()
	a.ui.send(ev("midi", s), false)
}

func (a *app) note(b0, b1, b2 byte) {
	a.ui.send(ev("n", []int64{int64(b0), int64(b1), int64(b2), time.Since(started).Milliseconds()}), false)
}

func randHex(n int) string { b := make([]byte, n); rand.Read(b); return hex.EncodeToString(b) }

func writeAtomic(path string, b []byte) error {
	tmp := path + ".tmp"
	f, err := os.Create(tmp)
	if err != nil {
		return err
	}
	_, err = f.Write(b)
	if err == nil {
		err = f.Sync()
	}
	if e := f.Close(); err == nil {
		err = e
	}
	if err != nil {
		return err
	}
	return os.Rename(tmp, path)
}

func (a *app) loadLibrary() []byte {
	for _, n := range []string{"library.json", "library.bak.json"} {
		if b, err := os.ReadFile(filepath.Join(a.dir, n)); err == nil && json.Valid(b) {
			return b
		}
	}
	return []byte("null")
}

func (a *app) saveLibrary(b []byte) error {
	a.saveMu.Lock()
	defer a.saveMu.Unlock()
	p := filepath.Join(a.dir, "library.json")
	if old, err := os.ReadFile(p); err == nil && json.Valid(old) {
		if err := writeAtomic(filepath.Join(a.dir, "library.bak.json"), old); err != nil {
			return err
		}
	}
	return writeAtomic(p, b)
}

func saveAudio(p string, r io.Reader) error {
	if err := os.MkdirAll(filepath.Dir(p), 0o700); err != nil {
		return err
	}
	f, err := os.Create(p + ".tmp")
	if err != nil {
		return err
	}
	_, err = io.Copy(f, r)
	if e := f.Close(); err == nil {
		err = e
	}
	if err == nil {
		return os.Rename(p+".tmp", p)
	}
	os.Remove(p + ".tmp")
	return err
}

func safeName(s string) string {
	s = strings.Map(func(r rune) rune {
		if r < 32 || strings.ContainsRune(`<>:"/\|?*`, r) {
			return '-'
		}
		return r
	}, s)
	s = strings.Trim(s, " .")
	if r := []rune(s); len(r) > 60 {
		s = strings.Trim(string(r[:60]), " .")
	}
	if s == "" {
		s = "Setup"
	}
	switch strings.ToUpper(s) { // noms réservés de Windows
	case "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "LPT1", "LPT2":
		s = "Setup " + s
	}
	return s
}

// export écrit le fichier à partager sans jamais remplacer un ancien fichier.
func (a *app) export(name, ext string, b []byte) (string, error) {
	if err := os.MkdirAll(a.docs, 0o755); err != nil {
		return "", err
	}
	base := safeName(name)
	for i := 1; i < 1000; i++ {
		n := base
		if i > 1 {
			n = fmt.Sprintf("%s (%d)", base, i)
		}
		p := filepath.Join(a.docs, n+ext)
		f, err := os.OpenFile(p, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0o644)
		if errors.Is(err, fs.ErrExist) {
			continue
		}
		if err != nil {
			return "", err
		}
		_, err = f.Write(b)
		if e := f.Close(); err == nil {
			err = e
		}
		return p, err
	}
	return "", errors.New("trop de fichiers du même nom")
}

func (a *app) openPath(p string) error {
	if !strings.EqualFold(filepath.Ext(p), fileExt) {
		return errors.New("ce n'est pas un fichier " + fileExt)
	}
	st, err := os.Stat(p)
	if err != nil {
		return err
	}
	if st.Size() > maxFile {
		return errors.New("fichier trop gros")
	}
	b, err := os.ReadFile(p)
	if err != nil {
		return err
	}
	a.mu.Lock()
	a.pending = append(a.pending, string(b))
	a.mu.Unlock()
	a.ui.send(ev("open", nil), false)
	return nil
}

// ---- le groupe : lecture seule, sur le réseau Wi-Fi local, seulement quand le chef l'active

func lanIPs() []string {
	var out []string
	ifs, _ := net.Interfaces()
	for _, i := range ifs {
		if i.Flags&net.FlagUp == 0 || i.Flags&net.FlagLoopback != 0 && !testMode {
			continue
		}
		as, _ := i.Addrs()
		for _, x := range as {
			if n, ok := x.(*net.IPNet); ok {
				if v4 := n.IP.To4(); v4 != nil && (v4.IsPrivate() || testMode) {
					s := v4.String()
					if strings.HasPrefix(s, "192.168.") { // le partage Wi-Fi d'un téléphone ou d'une box, en premier
						out = append([]string{s}, out...)
					} else {
						out = append(out, s)
					}
				}
			}
		}
	}
	return out
}

func (a *app) teamInfo() map[string]any {
	m := map[string]any{"on": a.teamSrv != nil, "urls": a.teamURL, "n": a.team.count()}
	if len(a.teamURL) > 0 {
		var qr []string
		for _, u := range a.teamURL {
			if b, err := qrcode.Encode(u, qrcode.Medium, 480); err == nil {
				qr = append(qr, "data:image/png;base64,"+base64.StdEncoding.EncodeToString(b))
			}
		}
		m["qr"] = qr
	}
	return m
}

func (a *app) teamStart() error {
	if a.teamSrv != nil {
		return nil
	}
	ips := lanIPs()
	if len(ips) == 0 {
		return errors.New("Aucun réseau Wi-Fi trouvé. Connecte l'ordinateur au partage de connexion d'un téléphone, puis réessaie.")
	}
	l, err := net.Listen("tcp4", ":47800")
	if err != nil {
		if l, err = net.Listen("tcp4", ":0"); err != nil {
			return err
		}
	}
	port := l.Addr().(*net.TCPAddr).Port
	m := http.NewServeMux()
	root := "/" + a.code + "/"
	m.HandleFunc("GET "+root+"{$}", func(w http.ResponseWriter, r *http.Request) { static(w, r, "follow.html") })
	m.HandleFunc("GET "+root+"events", func(w http.ResponseWriter, r *http.Request) {
		if a.team.count() >= 100 {
			http.Error(w, "groupe complet", 503)
			return
		}
		a.team.serve(w, r, func() { a.ui.send(ev("team", a.team.count()), false) })
	})
	for _, f := range []string{"theory.js", "stage.js", "follow.js", "style.css", "Inter-Regular.otf", "Inter-Bold.otf", "metal.jpg", "grain.jpg"} {
		m.HandleFunc("GET "+root+f, func(w http.ResponseWriter, r *http.Request) { static(w, r, f) })
	}
	a.teamSrv = &http.Server{Handler: m, ReadHeaderTimeout: 5 * time.Second}
	a.teamURL = nil
	for _, ip := range ips {
		a.teamURL = append(a.teamURL, fmt.Sprintf("http://%s:%d/%s/", ip, port, a.code))
	}
	go a.teamSrv.Serve(l)
	return nil
}

func (a *app) teamStop() {
	if a.teamSrv != nil {
		a.teamSrv.Close()
		a.teamSrv, a.teamURL = nil, nil
	}
}

func static(w http.ResponseWriter, r *http.Request, name string) {
	w.Header().Set("Content-Security-Policy", "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; media-src blob:; style-src 'self' 'unsafe-inline'; img-src 'self' data:; base-uri 'none'; form-action 'none'")
	w.Header().Set("X-Content-Type-Options", "nosniff")
	w.Header().Set("Cache-Control", "no-cache")
	// jamais laissé au registre de Windows, qui peut se tromper de type
	if t := map[string]string{".otf": "font/otf", ".js": "text/javascript; charset=utf-8", ".wasm": "application/wasm", ".json": "application/json", ".bin": "application/octet-stream"}[filepath.Ext(name)]; t != "" {
		w.Header().Set("Content-Type", t)
	}
	sub, _ := fs.Sub(webFS, "web")
	http.ServeFileFS(w, r, sub, name)
}

// ---- serveur de l'interface (127.0.0.1 seulement, protégé par un jeton)

func (a *app) handler(host string) http.Handler {
	m := http.NewServeMux()
	api := func(pat string, f func(r *http.Request) (any, error)) {
		m.HandleFunc(pat, func(w http.ResponseWriter, r *http.Request) {
			if r.Header.Get("X-Token") != a.token {
				http.Error(w, "refusé", 403)
				return
			}
			r.Body = http.MaxBytesReader(w, r.Body, 4*maxFile)
			v, err := f(r)
			if err != nil {
				http.Error(w, err.Error(), 400)
				return
			}
			w.Header().Set("Content-Type", "application/json")
			if b, ok := v.([]byte); ok {
				w.Write(b)
				return
			}
			json.NewEncoder(w).Encode(v)
		})
	}
	body := func(r *http.Request) ([]byte, error) {
		b, err := io.ReadAll(r.Body)
		if err == nil && !json.Valid(b) {
			err = errors.New("données invalides")
		}
		return b, err
	}
	api("GET /api/library", func(r *http.Request) (any, error) { return a.loadLibrary(), nil })
	api("PUT /api/library", func(r *http.Request) (any, error) {
		b, err := body(r)
		if err == nil {
			err = a.saveLibrary(b)
		}
		return true, err
	})
	api("POST /api/live", func(r *http.Request) (any, error) {
		b, err := body(r)
		if err == nil {
			a.team.send(ev("live", json.RawMessage(b)), true)
		}
		return true, err
	})
	api("POST /api/export", func(r *http.Request) (any, error) {
		var q struct {
			Name, Kind string
			Data       json.RawMessage
		}
		if err := json.NewDecoder(r.Body).Decode(&q); err != nil {
			return nil, err
		}
		ext, b := fileExt, []byte(q.Data)
		if q.Kind == "musicxml" { // partition : du texte, pas du JSON
			var s string
			if err := json.Unmarshal(q.Data, &s); err != nil {
				return nil, err
			}
			ext, b = ".musicxml", []byte(s)
		}
		p, err := a.export(q.Name, ext, b)
		if err == nil {
			reveal(p)
		}
		return p, err
	})
	api("GET /api/pending", func(r *http.Request) (any, error) {
		a.mu.Lock()
		defer a.mu.Unlock()
		p := a.pending
		a.pending = nil
		if p == nil {
			p = []string{}
		}
		return p, nil
	})
	api("GET /api/midi", func(r *http.Request) (any, error) { a.mu.Lock(); defer a.mu.Unlock(); return a.midi, nil })
	api("POST /api/midi/out", func(r *http.Request) (any, error) {
		var s string
		if err := json.NewDecoder(r.Body).Decode(&s); err != nil {
			return nil, err
		}
		return true, setMidiOut(s)
	})
	api("POST /api/team", func(r *http.Request) (any, error) {
		var on bool
		if err := json.NewDecoder(r.Body).Decode(&on); err != nil {
			return nil, err
		}
		a.mu.Lock()
		defer a.mu.Unlock()
		if on {
			if err := a.teamStart(); err != nil {
				return nil, err
			}
		} else {
			a.teamStop()
		}
		return a.teamInfo(), nil
	})
	api("POST /api/fullscreen", func(r *http.Request) (any, error) {
		var on bool
		err := json.NewDecoder(r.Body).Decode(&on)
		if err == nil {
			setFullscreen(on)
		}
		return hasWindow(), err
	})
	api("POST /api/open", func(r *http.Request) (any, error) {
		var p string
		if err := json.NewDecoder(r.Body).Decode(&p); err != nil {
			return nil, err
		}
		focusWindow()
		if p == "" {
			return true, nil
		}
		return true, a.openPath(p)
	})
	m.HandleFunc("GET /api/events", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("k") != a.token {
			http.Error(w, "refusé", 403)
			return
		}
		a.ui.serve(w, r, func() {})
	})
	if testMode {
		var out string
		api("POST /api/test/eval", func(r *http.Request) (any, error) {
			var js string
			err := json.NewDecoder(r.Body).Decode(&js)
			evalWindow(js)
			return true, err
		})
		api("POST /api/test/out", func(r *http.Request) (any, error) {
			a.mu.Lock()
			defer a.mu.Unlock()
			return true, json.NewDecoder(r.Body).Decode(&out)
		})
		api("GET /api/test/out", func(r *http.Request) (any, error) { a.mu.Lock(); defer a.mu.Unlock(); return out, nil })
		api("POST /api/test/midi", func(r *http.Request) (any, error) {
			var n []int
			err := json.NewDecoder(r.Body).Decode(&n)
			if err == nil && len(n) == 3 {
				a.note(byte(n[0]), byte(n[1]), byte(n[2]))
			}
			return true, err
		})
	}
	// le son des écoutes, gardé à côté de la bibliothèque
	m.HandleFunc("/api/audio/{id}", func(w http.ResponseWriter, r *http.Request) {
		id := r.PathValue("id")
		if r.Header.Get("X-Token") != a.token || len(id) < 6 || len(id) > 20 || strings.Trim(id, "abcdefghijklmnopqrstuvwxyz0123456789") != "" {
			http.Error(w, "refusé", 403)
			return
		}
		p := filepath.Join(a.dir, "ecoutes", id+".son")
		switch r.Method {
		case "GET":
			w.Header().Set("Content-Type", "application/octet-stream")
			w.Header().Set("Cache-Control", "no-store")
			http.ServeFile(w, r, p)
		case "PUT":
			if err := saveAudio(p, http.MaxBytesReader(w, r.Body, 160<<20)); err != nil {
				http.Error(w, err.Error(), 400)
			}
		case "DELETE":
			os.Remove(p)
		default:
			http.Error(w, "refusé", 405)
		}
	})
	m.HandleFunc("GET /ia/{f}", func(w http.ResponseWriter, r *http.Request) { static(w, r, "ia/"+r.PathValue("f")) })
	m.HandleFunc("GET /{f}", func(w http.ResponseWriter, r *http.Request) { static(w, r, r.PathValue("f")) })
	m.HandleFunc("GET /{$}", func(w http.ResponseWriter, r *http.Request) {
		if a.lic.open() {
			static(w, r, "app.html")
		} else {
			static(w, r, "licence.html")
		}
	})
	api("GET /api/licence", func(r *http.Request) (any, error) { return a.lic.state(), nil })
	api("POST /api/licence/essai", func(r *http.Request) (any, error) { return true, a.lic.startDemo() })
	api("POST /api/licence", func(r *http.Request) (any, error) {
		var k string
		if err := json.NewDecoder(r.Body).Decode(&k); err != nil {
			return nil, err
		}
		return true, a.lic.activate(k)
	})
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Host != host { // empêche un site web de viser le programme
			http.Error(w, "refusé", 403)
			return
		}
		// sans licence ni démo, seul l'écran de la licence répond
		if p := r.URL.Path; strings.HasPrefix(p, "/api/") && !strings.HasPrefix(p, "/api/licence") && p != "/api/open" && !a.lic.open() {
			http.Error(w, "Il faut une licence.", 402)
			return
		}
		m.ServeHTTP(w, r)
	})
}

type instance struct{ Addr, Token string }

// already : si le programme tourne déjà, on lui confie le fichier et on s'arrête.
func already(dir, file string) bool {
	b, err := os.ReadFile(filepath.Join(dir, "instance.json"))
	var in instance
	if err != nil || json.Unmarshal(b, &in) != nil || !strings.HasPrefix(in.Addr, "127.0.0.1:") {
		return false
	}
	q, _ := json.Marshal(file)
	req, err := http.NewRequest("POST", "http://"+in.Addr+"/api/open", strings.NewReader(string(q)))
	if err != nil {
		return false
	}
	req.Header.Set("X-Token", in.Token)
	c := http.Client{Timeout: 2 * time.Second}
	res, err := c.Do(req)
	if err != nil {
		return false
	}
	res.Body.Close()
	return res.StatusCode != 403
}

func main() {
	cfg, err := os.UserConfigDir()
	if err != nil {
		fatal(err)
	}
	dir := filepath.Join(cfg, appName)
	if err := os.MkdirAll(dir, 0o700); err != nil {
		fatal(err)
	}
	file := ""
	if len(os.Args) > 1 {
		if file, err = filepath.Abs(os.Args[1]); err != nil {
			file = ""
		}
	}
	if already(dir, file) {
		return
	}
	a := &app{lic: openLicence(dir), dir: dir, docs: filepath.Join(documents(), appName), token: randHex(16), ui: newHub(), team: newHub(), midi: midiState{In: []string{}, Busy: []string{}, Outs: []string{}}}
	cp := filepath.Join(dir, "groupe.txt") // code fixe : les membres peuvent garder le lien
	if b, err := os.ReadFile(cp); err == nil && len(b) == 8 {
		a.code = string(b)
	} else {
		a.code = randHex(4)
		os.WriteFile(cp, []byte(a.code), 0o600)
	}
	l, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		fatal(err)
	}
	addr := l.Addr().String()
	inst, _ := json.Marshal(instance{addr, a.token})
	ip := filepath.Join(dir, "instance.json")
	writeAtomic(ip, inst)
	defer os.Remove(ip)
	if file != "" {
		if err := a.openPath(file); err != nil {
			a.pending = append(a.pending, "")
		}
	}
	go http.Serve(l, a.handler(addr))
	go runMidi(a)
	runWindow("http://"+addr+"/#"+a.token, dir)
	a.teamStop()
}
