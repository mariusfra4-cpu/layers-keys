package main

import "testing"

// les décors gardés en mémoire (boutons, curseurs, pistes, presets) donnent exactement la même image qu'un dessin complet
func TestMemoMemeImage(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	a := NewCanvasScaled(WinW, WinH, 1.5)
	steps := []func(){
		func() {}, func() { u.sel = 3 }, func() { u.cfg.Cur = 2 }, func() { u.eng.ch[1].Mute = true },
		func() { u.eng.ch[2].Vol = 0.3 }, func() { u.sel = 0; u.cfg.Cur = 0 }, func() { u.eng.ch[1].Mute = false },
	}
	for k, f := range steps {
		f()
		u.Draw(a)
		a.Texts, a.AllTexts = a.Texts[:0], a.AllTexts[:0]
		b := NewCanvasScaled(WinW, WinH, 1.5)
		u.Draw(b)
		d := 0
		for i := range a.Pix {
			if a.Pix[i] != b.Pix[i] {
				d++
			}
		}
		if d != 0 {
			t.Errorf("étape %d : %d pixels différents", k, d)
		}
	}
}
