//go:build darwin && !vst3 && !au

package main

// Sortie audio du Mac : CoreAudio (AudioQueue) via la bibliothèque oto, sans compilateur C.

import (
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"sync"
	"time"

	"github.com/ebitengine/oto/v3"
)

func init() {
	bufferChoices = append(bufferChoices, 2048, 3072, 4096, 6144)
	defaultAPI = apiCoreAudio
	defaultDeviceName = "celle du Mac"
}

func audioAPIs() []string { return []string{apiCoreAudio} }
func audioDevices(api string) []string {
	var names []string
	for _, d := range macOutputDevices() {
		names = append(names, d.name)
	}
	lklog("cartes son vues : %v", names)
	return names
}

// Le système audio ne permet de créer qu'un seul contexte par exécution : on le garde pour toute la session.
var (
	macAudioMu  sync.Mutex
	macCtx      *oto.Context
	macCtxRate  int
	macCtxFrame int
	macCtxUID   string
)

// lit le moteur directement : il calcule le son au moment où la carte son en a besoin
type engReader struct {
	e   *Engine
	buf []int16
}

func (r *engReader) Read(p []byte) (int, error) {
	frames := len(p) / 4
	if frames > 512 {
		frames = 512
	}
	if frames == 0 {
		return 0, nil
	}
	if cap(r.buf) < frames*2 {
		r.buf = make([]int16, 1024)
	}
	b := r.buf[:frames*2]
	r.e.Render(b)
	for i, v := range b {
		p[2*i] = byte(v)
		p[2*i+1] = byte(uint16(v) >> 8)
	}
	return frames * 4, nil
}

type macAudio struct {
	player *oto.Player
	info   string
}

func (m *macAudio) Close() {
	if m.player != nil {
		m.player.Pause()
		m.player.Close()
		m.player = nil
	}
}
func (m *macAudio) Info() string { return m.info }
func (m *macAudio) Panel()       {}

func openAudio(e *Engine, cfg AudioCfg) (audioBackend, string, error) {
	macAudioMu.Lock()
	defer macAudioMu.Unlock()
	rate := cfg.Rate
	if rate == 0 {
		rate = 48000
	}
	frames := cfg.Buffer
	if frames == 0 {
		// automatique : 512 images (≈ 10 ms), rapide pour jouer. Si le Mac ne suit pas, le gardien (macWatchdog)
		// le voit en 3 secondes et passe tout seul à 2048 images (≈ 43 ms), puis à 6144 (≈ 130 ms).
		frames = 512
	}
	// en dessous de 512 images, le Mac ne réclame que la moitié du son (journal d'un M4 Max avec carte USB) : 512 minimum
	frames = clamp(frames, 512, 8192)
	note := ""
	// carte son : celle choisie dans le menu, sinon celle des Réglages Système.
	// Elle doit être connue AVANT la création de la sortie : le Mac refuse de la changer une fois le son démarré.
	uid := ""
	if cfg.Device != "" {
		uid = macDeviceUID(cfg.Device)
		if uid == "" {
			lklog("carte son « %s » introuvable : sortie du Mac utilisée", cfg.Device)
		}
	}
	if uid == "" {
		uid = macDefaultUID()
	}
	// 1) sortie AUHAL (comme les logiciels de musique) ; 2) sinon, l'ancienne file audio (oto) en secours
	if macCtx == nil && !halDisabled() {
		label := "sortie du Mac"
		if cfg.Device != "" {
			label = cfg.Device
		}
		hf := cfg.Buffer
		if hf == 0 {
			hf = 256
		}
		hf = clamp(hf, 64, 4096)
		h, err := openHAL(e, uid, label, hf)
		if err == nil {
			lklog("carte son : %q (uid %s) par AUHAL", cfg.Device, uid)
			go halWatch(h)
			return h, h.info, nil
		}
		lklog("AUHAL impossible (%v) : ancienne sortie audio utilisée", err)
	}
	var devErr error
	if macCtx == nil || uid != macCtxUID { // sinon : déjà la bonne carte, rien à changer
		devErr = oto.SetOutputDeviceUID(uid)
	}
	if devErr != nil {
		lklog("carte son : changement impossible en cours de route (%v)", devErr)
		if macCtx != nil && uid != macCtxUID {
			// le Mac refuse de changer de carte une fois le son démarré : le logiciel se relance tout seul sur la nouvelle carte
			if macAudioRestart != nil {
				note += " · nouvelle carte son : le logiciel redémarre…"
				go func() { time.Sleep(400 * time.Millisecond); macAudioRestart() }()
			} else {
				note += " · pour changer de carte son : ferme et rouvre le logiciel"
			}
		}
	} else {
		lklog("carte son : %q (uid %s)", cfg.Device, uid)
	}
	if macCtx == nil {
		ctx, ready, err := oto.NewContext(&oto.NewContextOptions{
			SampleRate:   rate,
			ChannelCount: 2,
			Format:       oto.FormatSignedInt16LE,
			BufferSize:   time.Duration(frames) * time.Second / time.Duration(rate),
		})
		if err != nil {
			return nil, "", err
		}
		select {
		case <-ready:
		case <-time.After(8 * time.Second):
			return nil, "", errors.New("la sortie audio du Mac ne répond pas")
		}
		if err := ctx.Err(); err != nil {
			return nil, "", err
		}
		macCtx, macCtxRate, macCtxFrame, macCtxUID = ctx, rate, frames, uid
	} else if rate != macCtxRate || frames != macCtxFrame {
		// le Mac ne change pas le tampon d'une sortie déjà ouverte : le logiciel se relance tout seul pour l'appliquer
		if macAudioRestart != nil {
			note = " · nouveau tampon : le logiciel redémarre…"
			go func() { time.Sleep(400 * time.Millisecond); macAudioRestart() }()
		} else {
			note = " · fréquence/tampon : relance le logiciel pour les changer"
		}
	}
	e.SetSampleRate(macCtxRate)
	p := macCtx.NewPlayer(&engReader{e: e})
	p.SetBufferSize(macCtxFrame * 4)
	p.Play()
	if frames < 6144 && macStall != nil {
		go macWatchdog(e, rate)
	}
	label := "sortie du Mac"
	if cfg.Device != "" {
		label = cfg.Device
	}
	info := fmt.Sprintf("CoreAudio · %s · %d Hz · ≈ %.0f ms%s", label, macCtxRate,
		float64(macCtxFrame)/float64(macCtxRate)*1000, note)
	return &macAudio{player: p, info: info}, info, nil
}

// macAudioRestart : enregistre les réglages et relance l'application (réglé par l'application autonome)
var macAudioRestart func()

// macStall : appelé quand le Mac ne réclame presque pas de son (petits tampons refusés par certains Mac) ; réglé par l'application
var macStall func()

var macWatchdogOnce sync.Once

// Après 3 secondes, la carte son doit avoir demandé environ 3 s de son. Sinon, on relance avec de gros tampons.
func macWatchdog(e *Engine, rate int) {
	p0, _ := e.DiagRead()
	time.Sleep(3 * time.Second)
	p1, _ := e.DiagRead()
	lklog("contrôle audio à 3 s : %d images demandées par le Mac (attendu environ %d)", p1-p0, rate*3)
	// moins de 75 % : le Mac saute une partie du son (craquements, son ralenti ou muet) → tampon plus grand
	if float64(p1-p0) >= 0.75*float64(rate)*3 {
		return
	}
	macWatchdogOnce.Do(func() {
		if macStall != nil {
			macStall()
		}
	})
}

// halDisabled : la sortie AUHAL a déjà échoué sur ce Mac (fichier témoin) → on reste sur l'ancienne sortie
func halMarker() string {
	d, err := os.UserConfigDir()
	if err != nil || d == "" {
		d = os.TempDir()
	}
	return filepath.Join(d, "LayersKeys", "auhal-off")
}

func halDisabled() bool {
	_, err := os.Stat(halMarker())
	return err == nil
}

// Après 3 secondes, la carte doit avoir réclamé environ 3 s de son. Sinon AUHAL ne marche pas sur ce Mac :
// on le note et on relance sur l'ancienne sortie.
func halWatch(h *halOut) {
	p0, _ := h.e.DiagRead()
	u0 := h.under.Load()
	time.Sleep(3 * time.Second)
	if halCur.Load() != h {
		return // sortie déjà remplacée
	}
	p1, _ := h.e.DiagRead()
	lklog("contrôle audio AUHAL à 3 s : %d images calculées (attendu environ %d), %d manquantes", p1-p0, h.rate*3, h.under.Load()-u0)
	if float64(p1-p0) >= 0.5*float64(h.rate)*3 {
		return
	}
	lklog("AUHAL : la carte ne réclame pas le son, retour à l'ancienne sortie")
	_ = os.MkdirAll(filepath.Dir(halMarker()), 0o755)
	_ = os.WriteFile(halMarker(), []byte("AUHAL muet sur ce Mac\n"), 0o644)
	if macAudioRestart != nil {
		macAudioRestart()
	}
}

// relance l'application (utilisé après avoir enregistré un réglage de tampon plus sûr)
func macRelaunch() {
	if exe, err := os.Executable(); err == nil {
		_ = exec.Command(exe).Start()
	}
	time.Sleep(300 * time.Millisecond)
	os.Exit(0)
}
