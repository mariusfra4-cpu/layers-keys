package main

import "testing"

// un clic sur une piste l'allume, un deuxième l'éteint ; la molette agit sur toutes les pistes allumées,
// mais les réglages du son restent propres à chaque piste
func TestSelectionPlusieursPistes(t *testing.T) {
	u, _, e := newTestUI(t, "")
	u.selectOnly(0)
	u.toggleTrack(1)
	u.toggleTrack(2)
	u.toggleTrack(4)
	if got := u.selTracks(); len(got) != 4 || got[0] != 0 || got[1] != 1 || got[2] != 2 || got[3] != 4 {
		t.Fatalf("pistes allumées : %v", got)
	}
	if u.sel != 4 {
		t.Fatalf("le panneau devrait montrer la dernière piste allumée (5), pas %d", u.sel+1)
	}
	u.toggleTrack(1) // deuxième clic : la piste s'éteint
	if u.isSel(1) || u.selCount() != 3 {
		t.Fatalf("piste 2 toujours allumée : %v", u.selTracks())
	}
	u.toggleTrack(4) // la piste montrée s'éteint : le panneau passe à une autre piste allumée
	if u.isSel(4) || !u.isSel(u.sel) {
		t.Fatalf("après extinction de la piste 5 : sel=%d pistes=%v", u.sel+1, u.selTracks())
	}
	u.Tick()
	for i := 0; i < nCh; i++ {
		if e.wheelOn(i) != u.isSel(i) {
			t.Errorf("piste %d : molette=%v sélection=%v", i+1, e.wheelOn(i), u.isSel(i))
		}
	}
	// la dernière piste allumée ne s'éteint pas
	u.selectOnly(3)
	u.toggleTrack(3)
	if u.selCount() != 1 || u.sel != 3 {
		t.Fatalf("la dernière piste doit rester sélectionnée : %v", u.selTracks())
	}
	// un réglage du son (MIDI Learn) ne touche que la piste montrée dans le panneau
	u.selectOnly(0)
	u.toggleTrack(1)
	before := e.ch[0].P[0]
	u.learnApply("p0", 127, true)
	if e.ch[0].P[0] != before {
		t.Errorf("le réglage de la piste 2 a changé la piste 1")
	}
}
