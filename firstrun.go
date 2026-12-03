package main

// Premier démarrage : le dossier de sons est analysé tout seul.
//  - Windows : le dossier choisi dans l'installateur (fichier « dossier-sons.txt » dans le dossier commun).
//  - Sinon (et sur Mac) : un dossier « Layers Keys Sounds » dans Musique, Documents, le Bureau… (le nom n'est
//    pas obligatoire : n'importe quel dossier avec des SF2, SF3, WAV ou MP3 se choisit aussi dans « Choisir un son »).
//  - Mac, aucun dossier trouvé : la fenêtre « Choisis ton dossier de sons » s'ouvre au premier démarrage.
// L'analyse tourne à part (jamais dans le son) ; une petite fenêtre montre l'avancement.

import (
	"io/fs"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"unicode/utf16"
)

const soundsFolderName = "Layers Keys Sounds"
const setupFolderFile = "dossier-sons.txt"
const setupLangFile = "langue.txt" // langue choisie dans l'installateur : fr, en, es ou pt

// dossier choisi dans l'installateur ("" s'il n'y en a pas) et sa « signature » (chemin + date du fichier)
var setupDirs = licenseDirs // dossiers où l'installateur laisse le fichier (remplaçable dans les tests)

func setupFolder() (dir, stamp string) {
	s, stamp := setupLine(setupFolderFile)
	if s == "" {
		return "", ""
	}
	return filepath.Clean(s), stamp
}

// première ligne d'un fichier laissé par l'installateur, et sa signature (texte + date du fichier)
func setupLine(name string) (line, stamp string) {
	for _, d := range setupDirs() {
		p := filepath.Join(d, name)
		b, err := os.ReadFile(p)
		if err != nil {
			continue
		}
		s := decodeText(b)
		s = strings.TrimSpace(strings.Split(strings.ReplaceAll(s, "\r", ""), "\n")[0])
		if s == "" {
			continue
		}
		return s, s + "|" + fileModTime(p).UTC().Format("2006-01-02T15:04:05")
	}
	return "", ""
}

// texte écrit par l'installateur : UTF-16 (avec BOM) ou UTF-8
func decodeText(b []byte) string {
	if len(b) >= 2 && b[0] == 0xFF && b[1] == 0xFE {
		u := make([]uint16, 0, len(b)/2)
		for i := 2; i+1 < len(b); i += 2 {
			u = append(u, uint16(b[i])|uint16(b[i+1])<<8)
		}
		return string(utf16.Decode(u))
	}
	return strings.TrimPrefix(string(b), "\xEF\xBB\xBF")
}

// endroits habituels du dossier « Layers Keys Sounds »
var soundsCandidates = defaultSoundsCandidates

// Mac : pas de page « dossier de sons » dans l'installateur, on la propose au premier démarrage
var askSoundsAtStart = runtime.GOOS == "darwin"

func defaultSoundsCandidates() []string {
	var out []string
	if h, err := os.UserHomeDir(); err == nil && h != "" {
		for _, sub := range []string{"Music", "Musique", "Documents", "Desktop", "Bureau", "Downloads", "Téléchargements", ""} {
			out = append(out, filepath.Join(h, sub, soundsFolderName))
		}
	}
	if runtime.GOOS == "windows" {
		for c := 'C'; c <= 'H'; c++ {
			out = append(out, string(c)+`:\`+soundsFolderName)
		}
	}
	return out
}

// hasSounds : le dossier contient-il au moins un son ? (s'arrête au premier trouvé)
func hasSounds(dir string) bool {
	found := false
	n := 0
	filepath.WalkDir(dir, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return nil
		}
		if n++; n > 20000 {
			return fs.SkipAll
		}
		if !d.IsDir() {
			if sf, au := isLibFile(d.Name()); sf || au {
				found = true
				return fs.SkipAll
			}
		}
		return nil
	})
	return found
}

func isDir(p string) bool {
	st, err := os.Stat(p)
	return err == nil && st.IsDir()
}

// firstRun : appelé une fois, au premier Tick (le logiciel est affiché, le son tourne déjà).
func (u *UI) firstRun() {
	if u.cfgPath == "" {
		return
	}
	// 0. la langue de l'installateur (une seule fois par installation ; ensuite c'est le choix dans Paramètres)
	if l, stamp := setupLine(setupLangFile); stamp != u.cfg.LangSetup {
		if code := strings.ToLower(l); code == "fr" || code == "en" || code == "es" || code == "pt" {
			u.cfg.Lang = code
			SetLang(langFromCode(code))
			u.setNotation()
		}
		u.cfg.LangSetup = stamp
		u.dirty = true
	}
	lib := u.library()
	u.libs.mu.Lock()
	cur, n, applied := lib.Dir, len(lib.Sounds), lib.Setup
	u.libs.mu.Unlock()

	// 1. le dossier choisi dans l'installateur (une seule fois par installation)
	if dir, stamp := setupFolder(); dir != "" && stamp != applied {
		u.libs.mu.Lock()
		if u.libs.lib != nil {
			cp := *u.libs.lib
			cp.Setup = stamp
			u.libs.lib = &cp
		}
		u.libs.mu.Unlock()
		if isDir(dir) && (filepath.Clean(cur) != dir || n == 0) {
			lklog("premier démarrage : dossier de sons de l'installateur : %s", dir)
			u.startWelcomeScan(dir)
			return
		}
		go u.libSave()
	}
	if cur != "" || n > 0 {
		return // la bibliothèque est déjà faite
	}
	// 2. un dossier « Layers Keys Sounds » aux endroits habituels
	empty := ""
	for _, d := range soundsCandidates() {
		if !isDir(d) {
			continue
		}
		if hasSounds(d) {
			lklog("premier démarrage : dossier de sons trouvé : %s", d)
			u.startWelcomeScan(d)
			return
		}
		if empty == "" {
			empty = d
		}
	}
	// 3. Mac (logiciel seul) : on ouvre « Choisis ton dossier de sons » une fois
	if askSoundsAtStart && !u.Plugin && !u.cfg.SoundsAsked {
		u.cfg.SoundsAsked = true
		u.dirty = true
		u.openSoundMenu(u.sel)
		if empty != "" {
			u.Toast(Tf("Mets tes sons dans le dossier « %s » (dans Musique), ou choisis ton dossier.", soundsFolderName))
		}
	}
}

func (u *UI) startWelcomeScan(dir string) {
	u.welcome = !u.Plugin
	u.libScan(dir)
}

// petite fenêtre « Analyse des sons… » au premier démarrage (le clavier joue pendant ce temps)
func (u *UI) drawWelcome(c *Canvas) {
	scanning, files := u.libScanning()
	if !scanning {
		u.welcome = false
		return
	}
	u.libs.mu.Lock()
	dir := ""
	if u.libs.lib != nil {
		dir = u.libs.lib.Dir
	}
	u.libs.mu.Unlock()
	w, h := 600, 230
	x, y := (c.W-w)/2, 190
	c.Rect(0, 0, c.W, c.H, 0x000000, 0.45)
	c.Glow(float64(x), float64(y), float64(w), float64(h), 14, 18, 0x000000, 0.6)
	c.RRect(float64(x), float64(y), float64(w), float64(h), 14, colPanel, 1)
	c.RRectStroke(float64(x), float64(y), float64(w), float64(h), 14, 2, colGold, 1)
	c.Text(x+30, y+22, w-60, 30, T("Bienvenue dans Layers Keys"), fontLg, colGold, 0)
	c.Text(x+30, y+62, w-60, 22, T("Analyse des sons…"), fontMdB, colText, 0)
	c.Text(x+30, y+86, w-60, 16, dir, fontXs, colText2, 0)
	// barre animée (on ne connaît pas le total à l'avance)
	bx, by, bw := float64(x+30), float64(y+116), float64(w-60)
	c.RRect(bx, by, bw, 12, 6, 0x05080e, 1)
	t := float64(u.now().UnixMilli()%1600) / 1600
	seg := bw * 0.3
	sx := bx + (bw-seg)*(0.5-0.5*math.Cos(2*math.Pi*t))
	c.RRectHGrad(sx, by, seg, 12, 6, colGoldDim, colGoldHi, 1)
	c.Text(x+30, y+136, w-60, 20, Tf("%d fichiers lus", files), fontSm, colText, 0)
	c.Text(x+30, y+162, w-60, 18, T("Une seule fois : ensuite tes sons sont gardés. Tu peux déjà jouer."), fontXs, colText2, 0)
	u.reg(region{r: rect{0, 0, c.W, c.H}, id: "welcomebg", down: func(int, int) {}})
	u.button(c, "welcomeHide", rect{x + w - 170, y + h - 44, 150, 30}, T("CONTINUER"), false, fontSm, func() { u.welcome = false })
	u.host.Invalidate()
}
