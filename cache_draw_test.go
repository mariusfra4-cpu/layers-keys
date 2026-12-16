//go:build !windows

package main

import (
	"testing"
	"time"
)

// Les dessins gardés en mémoire (boutons rotatifs, clavier, bandeau, fond des fenêtres en verre)
// doivent donner exactement la même image qu'un dessin complet.
func TestDessinGardeIdentique(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	t0 := time.Now()
	u.now = func() time.Time { return t0 } // horloge figée : les touches animées sont au même point dans les deux images
	for i := 0; i < 4; i++ {
		u.loadSource(i, SrcCfg{Kind: "builtin", Builtin: iGrand})
	}
	check := func(name string, scale float64) {
		t.Helper()
		ref := NewCanvasScaled(WinW, WinH, scale)
		SharedTextRenderer().Attach(ref)
		u.Draw(ref)
		c := NewCanvasScaled(WinW, WinH, scale)
		SharedTextRenderer().Attach(c)
		u.Draw(c)
		u.Draw(c) // deuxième image : tout vient de la mémoire
		for i := range ref.Pix {
			if ref.Pix[i] != c.Pix[i] {
				t.Fatalf("%s ×%.1f : pixel %d différent (%06x au lieu de %06x)", name, scale, i, c.Pix[i], ref.Pix[i])
			}
		}
	}
	for _, sc := range []float64{1, 2} {
		check("écran", sc)
		u.counts[60], u.counts[61] = 1, 1
		check("notes jouées", sc)
		u.counts[60], u.counts[61] = 0, 0
		u.sel = 3
		check("autre piste", sc)
		u.openSoundMenu(0)
		check("bibliothèque", sc)
		u.closeOverlay()
		u.OpenSettings()
		check("paramètres", sc)
		u.closeOverlay()
	}
}

// Une fenêtre ouverte : après un geste, le fond est redessiné tout de suite (pas d'image figée en retard).
func TestFondVerreApresGeste(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	u.openSoundMenu(0)
	c := NewCanvas(WinW, WinH)
	u.Draw(c)
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand}) // le fond change…
	u.MouseUp(0, 0)                                           // …à la suite d'un geste
	u.Draw(c)
	ref := NewCanvas(WinW, WinH)
	u.Draw(ref)
	for i := range ref.Pix {
		if ref.Pix[i] != c.Pix[i] {
			t.Fatalf("fond pas à jour après un geste (pixel %d)", i)
		}
	}
}

// les touches jouées s'allument à chaque nouvel accord (le dessin gardé en mémoire ne doit pas resservir)
func TestClavierSuitLesNotes(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	cur := time.Now()
	u.now = func() time.Time { return cur }
	c := NewCanvas(WinW, WinH)
	SharedTextRenderer().Attach(c)
	px := func(n int) uint32 {
		x := u.whiteX[n] + whiteW/2
		return c.Pix[(kbY+whiteH-30)*c.PW+x]
	}
	u.Draw(c)
	off := px(60)
	u.MidiMsg(0x90 | 60<<8 | 100<<16)
	u.MidiMsg(0x90 | 64<<8 | 100<<16)
	u.Draw(c)
	if px(60) == off || px(64) == off {
		t.Fatal("les notes jouées ne s'allument pas sur le clavier")
	}
	u.MidiMsg(0x80 | 60<<8)
	u.MidiMsg(0x80 | 64<<8)
	u.MidiMsg(0x90 | 67<<8 | 100<<16)
	u.Draw(c)
	cur = cur.Add(time.Second) // la touche lâchée a fini de remonter
	u.Draw(c)
	if px(60) != off || px(67) == off {
		t.Fatal("le clavier garde l'ancien accord")
	}
}
