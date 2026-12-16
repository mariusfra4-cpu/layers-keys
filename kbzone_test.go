package main

import (
	"testing"
	"time"
)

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

// toucher : la touche descend au fond, puis remonte avec un petit rebond et s'arrête au repos
func TestToucherTouche(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	cur := time.Date(2026, 1, 1, 0, 0, 0, 0, time.UTC)
	u.now = func() time.Time { return cur }
	u.counts[60] = 1
	u.keysMotion()
	if d, anim := u.keyDepth(60, cur); d != 0 || !anim {
		t.Fatalf("au moment de l'appui : d=%v anim=%v", d, anim)
	}
	cur = cur.Add(40 * time.Millisecond)
	if d, _ := u.keyDepth(60, cur); d != 1 {
		t.Fatalf("touche tenue : d=%v, attendu au fond", d)
	}
	u.counts[60] = 0
	u.keysMotion()
	rebond := false
	prev := 1.0
	for ms := 10; ms <= 400; ms += 10 {
		d, _ := u.keyDepth(60, cur.Add(time.Duration(ms)*time.Millisecond))
		if d > prev+1e-9 {
			rebond = true
		}
		prev = d
	}
	if !rebond {
		t.Fatal("la touche remonte sans rebond")
	}
	cur = cur.Add(time.Second)
	if d, anim := u.keyDepth(60, cur); d != 0 || anim {
		t.Fatalf("après la remontée : d=%v anim=%v", d, anim)
	}
	u.keysMotion()
	if u.kbAnim {
		t.Fatal("plus rien ne bouge : l'écran ne doit plus être redessiné")
	}
}
