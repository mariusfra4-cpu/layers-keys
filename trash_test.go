package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

// corbeille : un son glissé dessus disparaît de la bibliothèque (et des favoris), puis « Restaurer » le fait revenir
func TestCorbeilleBibliotheque(t *testing.T) {
	u, _, _ := newTestUI(t, filepath.Join(t.TempDir(), "config.json"))
	t.Cleanup(waitLibSaves)
	a := LibSound{Name: "GFX 4 PAD Shimmer", File: "/s/pads.sf2", Kind: "sf2", Bank: 0, Prog: 4, Cat: catPad}
	b := LibSound{Name: "Warm Pad", File: "/s/pads.sf2", Kind: "sf2", Bank: 0, Prog: 5, Cat: catPad}
	u.libs.mu.Lock()
	u.libs.lib = &Library{Version: libVersion, Dir: "/s", Sounds: []LibSound{a, b}, Favs: []string{a.favKey()}}
	u.libs.mu.Unlock()
	u.libTrashSound(a)
	u.libs.mu.Lock()
	l := u.libs.lib
	u.libs.mu.Unlock()
	cats := l.byCat()
	if len(cats[catPad]) != 1 || cats[catPad][0].Prog != 5 {
		t.Fatalf("le son jeté est encore affiché : %+v", cats[catPad])
	}
	if l.favSet()[a.favKey()] {
		t.Fatal("le son jeté est resté en favori")
	}
	// une nouvelle analyse garde la corbeille (copie de la bibliothèque, nouveaux sons)
	cp := *l
	cp.Sounds = []LibSound{a, b}
	if n := len(cp.byCat()[catPad]); n != 1 {
		t.Fatalf("après analyse : %d sons, attendu 1", n)
	}
	u.libRestoreTrash()
	u.libs.mu.Lock()
	l = u.libs.lib
	u.libs.mu.Unlock()
	if n := len(l.byCat()[catPad]); n != 2 {
		t.Fatalf("restaurer : %d sons, attendu 2", n)
	}
}

// le fichier quitte l'ordinateur : un WAV tout de suite, un SF2 seulement quand tous ses sons sont jetés,
// un SF2 encore ouvert au prochain démarrage
func TestCorbeilleSupprimeLeFichier(t *testing.T) {
	if fullDelete {
		t.Skip("version JB : voir trash_jb_test.go")
	}
	dir := t.TempDir()
	u, _, _ := newTestUI(t, filepath.Join(t.TempDir(), "config.json"))
	t.Cleanup(waitLibSaves)
	wav, sf, open := filepath.Join(dir, "a.wav"), filepath.Join(dir, "p.sf2"), filepath.Join(dir, "o.sf2")
	for _, f := range []string{wav, sf, open} {
		if err := os.WriteFile(f, []byte("x"), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	w := LibSound{Name: "Pad", File: wav, Kind: "audio", Cat: catPad}
	a := LibSound{Name: "A", File: sf, Kind: "sf2", Prog: 1, Cat: catPad}
	b := LibSound{Name: "B", File: sf, Kind: "sf2", Prog: 2, Cat: catPad}
	o := LibSound{Name: "O", File: open, Kind: "sf2", Prog: 0, Cat: catPad}
	u.libs.mu.Lock()
	u.libs.lib = &Library{Version: libVersion, Dir: dir, Sounds: []LibSound{w, a, b, o}}
	u.libs.mu.Unlock()
	u.mu.Lock()
	u.sf2s[open] = &SF2{}
	u.mu.Unlock()
	wait := func(f string, gone bool) {
		for i := 0; i < 200 && fileExists(f) == gone; i++ {
			time.Sleep(10 * time.Millisecond)
		}
		if fileExists(f) == gone {
			t.Fatalf("%s : présent=%v", f, !gone)
		}
	}
	if !u.libTrashSound(w) {
		t.Fatal("le WAV doit partir de l'ordinateur")
	}
	wait(wav, true)
	if u.libTrashSound(a) {
		t.Fatal("le SF2 contient encore B : il ne doit pas être supprimé")
	}
	time.Sleep(50 * time.Millisecond)
	if !fileExists(sf) {
		t.Fatal("SF2 supprimé alors qu'un son était gardé")
	}
	u.libTrashSound(b)
	wait(sf, true)
	u.libTrashSound(o)
	time.Sleep(100 * time.Millisecond)
	if !fileExists(open) {
		t.Fatal("un SF2 ouvert ne doit pas être supprimé pendant qu'il joue")
	}
	u.libs.mu.Lock()
	l := u.libs.lib
	u.libs.mu.Unlock()
	if len(l.Sounds) != 1 || len(l.Pending) != 1 || l.Pending[0] != open {
		t.Fatalf("bibliothèque : %d sons, en attente %v", len(l.Sounds), l.Pending)
	}
	// redémarrage : rien n'est ouvert, le fichier en attente part
	u.mu.Lock()
	delete(u.sf2s, open)
	u.mu.Unlock()
	u.libDeleteFiles(l.Pending)
	if fileExists(open) {
		t.Fatal("le fichier en attente n'a pas été supprimé")
	}
	u.libs.mu.Lock()
	l = u.libs.lib
	u.libs.mu.Unlock()
	if len(l.Sounds) != 0 || len(l.Pending) != 0 || len(l.Hidden) != 0 {
		t.Fatalf("reste : sons %d, attente %v, cachés %v", len(l.Sounds), l.Pending, l.Hidden)
	}
}

// les enregistrements se font à part : on les laisse finir avant d'effacer le dossier du test
func waitLibSaves() {
	time.Sleep(150 * time.Millisecond)
	libSaveMu.Lock()
	libSaveMu.Unlock() //nolint:staticcheck
}
