//go:build jb

package main

import (
	"os"
	"path/filepath"
	"testing"
)

// version JB : un son jeté est retiré de son pack ; le dernier son jeté efface le fichier ; un pack ouvert attend
func TestCorbeilleJBSupprimeDuPack(t *testing.T) {
	dir := t.TempDir()
	u, _, _ := newTestUI(t, filepath.Join(t.TempDir(), "config.json"))
	t.Cleanup(waitLibSaves)
	p := filepath.Join(dir, "pack.sf2")
	os.WriteFile(p, testBank(), 0o644)
	s, _ := OpenSF2(p)
	var snd []LibSound
	for _, pr := range s.Presets() {
		snd = append(snd, LibSound{Name: pr.Name, File: p, Kind: "sf2", Bank: pr.Bank, Prog: pr.Num, Cat: catPiano})
	}
	s.Close()
	u.libs.mu.Lock()
	u.libs.lib = &Library{Version: libVersion, Dir: dir, Sounds: snd}
	u.libs.mu.Unlock()
	wait := func(cond func() bool) {
		for i := 0; i < 300 && !cond(); i++ {
			waitLibSaves()
		}
		if !cond() {
			t.Fatal("délai dépassé")
		}
	}
	count := func() int {
		s, err := OpenSF2(p)
		if err != nil {
			return -1
		}
		defer s.Close()
		return len(s.Presets())
	}
	n0 := count()
	// pack ouvert (son écouté) : il est fermé puis modifié tout de suite
	sf, _ := u.getSF2(p)
	if sf == nil || sf.view() != nil {
		t.Fatal("la version JB ne doit pas projeter le pack en mémoire")
	}
	u.libTrashSound(snd[1])
	wait(func() bool { return count() == n0-1 })
	if len(u.library().Sounds) != n0-1 {
		t.Fatalf("bibliothèque : %d sons", len(u.library().Sounds))
	}
	// pack ouvert pendant qu'un son se charge : il ne peut pas être fermé, il est traité plus tard
	u.mu.Lock()
	u.sf2s[p] = &SF2{}
	u.loading[0] = true
	u.mu.Unlock()
	u.libTrashSound(snd[2])
	waitLibSaves()
	if count() != n0-1 || len(u.library().PendPre) != 1 {
		t.Fatalf("pack ouvert modifié (%d sons) ou pas en attente (%v)", count(), u.library().PendPre)
	}
	u.mu.Lock()
	u.loading[0] = false
	u.mu.Unlock()
	u.libPurgePresets(u.library().PendPre)
	if count() != n0-2 || len(u.library().PendPre) != 0 {
		t.Fatalf("en attente non traité : %d sons", count())
	}
	// on jette tout le reste : le fichier disparaît
	for _, s := range u.library().Sounds {
		u.libTrashSound(s)
		waitLibSaves()
	}
	wait(func() bool { return !fileExists(p) })
	if len(u.library().Sounds) != 0 {
		t.Fatalf("il reste %d sons", len(u.library().Sounds))
	}
}
