package main

import (
	"testing"
	"time"
)

// Paramètres ouverts : le clavier derrière la fenêtre s'allume tout de suite (pas d'image figée),
// et l'image est la même que si tout l'écran avait été redessiné.
func TestClavierEnDirectDerriereLesParametres(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	t0 := time.Now()
	u.now = func() time.Time { return t0 } // horloge figée : les deux images voient les touches au même point
	c := NewCanvas(WinW, WinH)
	u.OpenSettings()
	u.Draw(c) // dessin complet : le fond est gardé
	for _, n := range []int{93, 95, 96} {
		u.counts[n] = 1
	}
	u.Draw(c) // fond recopié + clavier en direct
	f := NewCanvas(WinW, WinH)
	u.Draw(f) // dessin complet de référence
	p := setWin
	diff := 0
	for i := range c.Pix {
		x, y := i%c.PW, i/c.PW
		if y < kbY-20 || (x >= p.x && x < p.x+p.w && y >= p.y && y < p.y+p.h) {
			continue // le haut de l'écran se rafraîchit 4 fois par seconde ; l'intérieur de la fenêtre est flouté
		}
		if c.Pix[i] != f.Pix[i] {
			diff++
		}
	}
	if diff > 0 {
		t.Fatalf("%d pixels du clavier ne sont pas à jour derrière la fenêtre", diff)
	}
}
