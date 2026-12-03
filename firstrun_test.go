package main

import (
	"os"
	"path/filepath"
	"testing"
)

func writeSound(t *testing.T, dir, name string) {
	os.MkdirAll(dir, 0o755)
	if err := os.WriteFile(filepath.Join(dir, name), wavBytes(), 0o644); err != nil {
		t.Fatal(err)
	}
}

// dossier choisi dans l'installateur : analysé tout seul au premier démarrage, une seule fois
func TestFirstRunSetupFolder(t *testing.T) {
	tmp := t.TempDir()
	common := filepath.Join(tmp, "commun")
	sons := filepath.Join(tmp, "D", "Mes sons")
	writeSound(t, filepath.Join(sons, "Pianos"), "Grand Piano.wav")
	writeSound(t, sons, "Warm Pad.wav")
	os.MkdirAll(common, 0o755)
	// l'installateur Windows écrit en UTF-16 avec BOM
	b := []byte{0xFF, 0xFE}
	for _, r := range sons + "\r\n" {
		b = append(b, byte(r), byte(r>>8))
	}
	os.WriteFile(filepath.Join(common, setupFolderFile), b, 0o644)
	oldS, oldC := setupDirs, soundsCandidates
	setupDirs = func() []string { return []string{common} }
	soundsCandidates = func() []string { return nil }
	defer func() { setupDirs, soundsCandidates = oldS, oldC }()

	cfg := filepath.Join(tmp, "cfg", "config.json")
	u, _, _ := newTestUI(t, cfg)
	u.firstRunDone = false
	u.Tick()
	if !u.welcome {
		t.Fatal("pas de fenêtre « Analyse des sons »")
	}
	drawUI(u)
	waitFor(t, func() bool { s, _ := u.libScanning(); return !s })
	if l := u.library(); l.Dir != sons || len(l.Sounds) != 2 {
		t.Fatalf("bibliothèque : %q %d", l.Dir, len(l.Sounds))
	}
	drawUI(u)
	if u.welcome {
		t.Fatal("la fenêtre reste après l'analyse")
	}
	// le plugin (ou le prochain démarrage) ne relance pas l'analyse
	waitFor(t, func() bool { return loadLibrary(libraryPath(cfg)).Setup != "" })
	p, _, _ := newTestUI(t, cfg)
	p.Plugin = true
	p.firstRunDone = false
	p.Tick()
	if s, _ := p.libScanning(); s || p.welcome {
		t.Fatal("analyse relancée")
	}
	if len(p.library().Sounds) != 2 {
		t.Fatal("le plugin ne voit pas les sons")
	}
}

// pas d'installateur (Mac) : un dossier « Layers Keys Sounds » est trouvé et analysé
func TestFirstRunSoundsFolder(t *testing.T) {
	tmp := t.TempDir()
	vide := filepath.Join(tmp, "Documents", soundsFolderName)
	os.MkdirAll(vide, 0o755)
	plein := filepath.Join(tmp, "Music", soundsFolderName)
	writeSound(t, plein, "Hammond B3.wav")
	oldS, oldC := setupDirs, soundsCandidates
	setupDirs = func() []string { return []string{filepath.Join(tmp, "rien")} }
	soundsCandidates = func() []string { return []string{vide, plein} }
	defer func() { setupDirs, soundsCandidates = oldS, oldC }()
	u, _, _ := newTestUI(t, filepath.Join(tmp, "cfg", "config.json"))
	u.firstRunDone = false
	u.Tick()
	waitFor(t, func() bool { s, _ := u.libScanning(); return !s && len(u.library().Sounds) == 1 })
	if u.library().Dir != plein {
		t.Fatalf("dossier : %q", u.library().Dir)
	}
	// une bibliothèque déjà faite n'est jamais remplacée
	writeSound(t, vide, "Autre.wav")
	v, _, _ := newTestUI(t, filepath.Join(tmp, "cfg", "config.json"))
	v.firstRunDone = false
	v.Tick()
	if s, _ := v.libScanning(); s {
		t.Fatal("bibliothèque déjà faite : pas de nouvelle analyse")
	}
}

func wavBytes() []byte { return []byte("RIFF\x04\x00\x00\x00WAVE") }

// Mac, aucun dossier : « Choisis ton dossier de sons » s'ouvre une seule fois
func TestFirstRunAskMac(t *testing.T) {
	tmp := t.TempDir()
	oldS, oldC, oldA := setupDirs, soundsCandidates, askSoundsAtStart
	setupDirs = func() []string { return nil }
	soundsCandidates = func() []string { return nil }
	askSoundsAtStart = true
	defer func() { setupDirs, soundsCandidates, askSoundsAtStart = oldS, oldC, oldA }()
	cfg := filepath.Join(tmp, "config.json")
	u, _, _ := newTestUI(t, cfg)
	u.firstRunDone = false
	u.Tick()
	if u.ov == nil || u.ov.custom == nil {
		t.Fatal("la fenêtre des sons ne s'ouvre pas")
	}
	u.closeOverlay()
	saveConfig(cfg, u.cfg)
	v, _, _ := newTestUI(t, cfg)
	v.firstRunDone = false
	v.Tick()
	if v.ov != nil {
		t.Fatal("proposé une deuxième fois")
	}
}

// la langue choisie dans l'installateur est appliquée une fois, puis le choix de l'utilisateur reste
func TestFirstRunLangue(t *testing.T) {
	tmp := t.TempDir()
	share := filepath.Join(tmp, "share")
	os.MkdirAll(share, 0755)
	os.WriteFile(filepath.Join(share, setupLangFile), []byte("pt\r\n"), 0644)
	oldS, oldC, oldA := setupDirs, soundsCandidates, askSoundsAtStart
	setupDirs = func() []string { return []string{share} }
	soundsCandidates = func() []string { return nil }
	askSoundsAtStart = false
	defer func() { setupDirs, soundsCandidates, askSoundsAtStart = oldS, oldC, oldA; SetLang(langFR) }()
	cfg := filepath.Join(tmp, "config.json")
	u, _, _ := newTestUI(t, cfg)
	u.firstRunDone = false
	u.Tick()
	if CurLang() != langPT || u.cfg.Lang != "pt" {
		t.Fatalf("langue %d %q", CurLang(), u.cfg.Lang)
	}
	u.cfg.Lang = "en" // l'utilisateur change dans Paramètres
	saveConfig(cfg, u.cfg)
	v, _, _ := newTestUI(t, cfg)
	v.firstRunDone = false
	v.Tick()
	if v.cfg.Lang != "en" {
		t.Fatalf("le choix de l'utilisateur est écrasé : %q", v.cfg.Lang)
	}
}
