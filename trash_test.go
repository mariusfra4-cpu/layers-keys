package main

import "testing"

// corbeille : un son glissé dessus disparaît de la bibliothèque (et des favoris), puis « Restaurer » le fait revenir
func TestCorbeilleBibliotheque(t *testing.T) {
	u, _, _ := newTestUI(t, "")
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
