package main

import "testing"

// ◀ ▶ décalent la zone du clavier MIDI d'une octave ; un clic sur une touche de l'écran joue la note de cette touche
func TestZoneClavierDecalee(t *testing.T) {
	u, _, e := newTestUI(t, "")
	clickID(t, u, "kbR")
	if e.octave != 1 {
		t.Fatalf("▶ : octave du clavier = %d, attendu 1", e.octave)
	}
	clickID(t, u, "kbR") // déjà au bout (Do8 atteint)
	if e.octave != 1 {
		t.Fatalf("▶ au bout : octave = %d", e.octave)
	}
	drawUI(u)
	x := u.whiteX[60] + whiteW/2
	u.MouseDown(x, kbY+whiteH-10)
	if !u.lit(60) || u.counts[48] != 1 {
		t.Fatalf("clic sur Do central : la touche doit s'allumer (counts=%v)", u.counts)
	}
	u.MouseUp(x, kbY+whiteH-10)
	clickID(t, u, "kbL")
	clickID(t, u, "kbL")
	if e.octave != -1 {
		t.Fatalf("◀◀ : octave = %d, attendu -1", e.octave)
	}
}
