package main

import (
	"os"
	"path/filepath"
	"testing"
)

// renommer un son : nom gardé dans le logiciel, fichier renommé dans l'ordinateur, piste et anciens projets suivent
func TestRenommerUnSon(t *testing.T) {
	dir := t.TempDir()
	u, _, _ := newTestUI(t, filepath.Join(t.TempDir(), "config.json"))
	t.Cleanup(waitLibSaves)
	wav := filepath.Join(dir, "Piano 1.wav")
	os.WriteFile(wav, makeWAV(440, 44100, 1, 16, false, 0.3, false, 60), 0o644)
	sf := filepath.Join(dir, "banque.sf2")
	os.WriteFile(sf, testBank(), 0o644)
	w := LibSound{Name: "Piano 1", File: wav, Kind: "audio", Cat: catPiano}
	a := LibSound{Name: "TestA", File: sf, Kind: "sf2", Bank: 0, Prog: 0, Cat: catPiano}
	b := LibSound{Name: "TestB", File: sf, Kind: "sf2", Bank: 0, Prog: 1, Cat: catPiano}
	u.libs.mu.Lock()
	u.libs.lib = &Library{Version: libVersion, Dir: dir, Sounds: []LibSound{w, a, b}, Favs: []string{w.favKey(), b.favKey()}}
	u.libs.mu.Unlock()
	u.srcCfg[0] = w.src()

	if msg := u.libRenameSound(w, "Grand Piano by JB"); msg == "" {
		t.Fatal("pas de message")
	}
	nw := filepath.Join(dir, "Grand Piano by JB.wav")
	if fileExists(wav) || !fileExists(nw) {
		t.Fatal("le fichier WAV n'a pas été renommé dans l'ordinateur")
	}
	if u.srcCfg[0].File != nw || u.srcCfg[0].Name != "Grand Piano by JB" {
		t.Fatalf("piste : %+v", u.srcCfg[0])
	}
	if got := soundName("Grand Piano by JB"); got != "Grand Piano by JB" {
		t.Fatalf("le nom choisi est modifié à l'affichage : %q", got)
	}
	l := u.library()
	if !l.favSet()["audio|"+nw] {
		t.Fatal("le favori a été perdu")
	}
	found := false
	for _, s := range l.byCat()[catPiano] {
		if s.File == nw && s.Name == "Grand Piano by JB" {
			found = true
		}
	}
	if !found {
		t.Fatal("la bibliothèque n'affiche pas le nouveau nom")
	}
	// un ancien projet qui pointe sur l'ancien fichier le retrouve
	if sc := u.libResolve(SrcCfg{Kind: "audio", File: wav, Name: "Piano 1"}); sc.File != nw || sc.Name != "Grand Piano by JB" {
		t.Fatalf("ancien chemin : %+v", sc)
	}

	// SF2 avec plusieurs sons : le nom est écrit dans le fichier, le fichier garde son nom
	u.libRenameSound(b, "Mon Piano Église")
	if !fileExists(sf) {
		t.Fatal("un SF2 qui contient d'autres sons ne doit pas changer de nom de fichier")
	}
	s2, err := OpenSF2(sf)
	if err != nil {
		t.Fatal(err)
	}
	names := map[int]string{}
	for _, p := range s2.Presets() {
		if p.Bank == 0 {
			names[p.Num] = p.Name
		}
	}
	s2.Close()
	if names[1] != "Mon Piano Eglise" || names[0] != "TestA" {
		t.Fatalf("noms dans le SF2 : %v", names)
	}
	if n := u.library().Names[b.favKey()]; n != "Mon Piano Église" {
		t.Fatalf("nom gardé : %q", n)
	}
	// le son se charge encore après renommage
	if _, err := OpenSF2(sf); err != nil {
		t.Fatal("SF2 abîmé :", err)
	}
	// nouvelle analyse du dossier : les noms restent
	snd, _ := scanLibrary(dir, nil)
	l = u.library()
	cp := *l
	cp.Sounds = snd
	ok1, ok2 := false, false
	for _, list := range cp.byCat() {
		for _, s := range list {
			if s.File == nw && s.Name == "Grand Piano by JB" {
				ok1 = true
			}
			if s.Prog == 1 && s.File == sf && s.Name == "Mon Piano Église" {
				ok2 = true
			}
		}
	}
	if !ok1 || !ok2 {
		t.Fatalf("après une nouvelle analyse : wav=%v sf2=%v", ok1, ok2)
	}
}
