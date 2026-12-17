package main

import (
	"path/filepath"
	"sync/atomic"
	"testing"
	"time"
)

// Ordinateur lent : l'écran ne redessine pas plus vite qu'une image toutes les 2 durées de dessin,
// et une note arrivée pendant ce temps est montrée à l'image suivante (jamais perdue).
func TestRythmeEcranOrdinateurLent(t *testing.T) {
	u, h, _ := newTestUI(t, filepath.Join(t.TempDir(), "c.json"))
	u.drawDur = 40 * time.Millisecond
	u.drawEnd = time.Now()
	atomic.StoreInt32(&h.inval, 0)
	u.MidiMsg(0x90 | 60<<8 | 100<<16)
	u.AnimTick()
	if n := atomic.LoadInt32(&h.inval); n != 0 {
		t.Fatalf("dessin lent : l'écran ne doit pas redessiner tout de suite (%d)", n)
	}
	if u.counts[60] == 0 || !u.midiLate {
		t.Fatal("la note doit être notée et attendre l'image suivante")
	}
	u.drawEnd = time.Now().Add(-100 * time.Millisecond)
	u.AnimTick()
	if atomic.LoadInt32(&h.inval) == 0 || u.midiLate {
		t.Fatal("la note doit être affichée dès que l'écran a le temps")
	}
	// ordinateur rapide : redessin immédiat
	u.drawDur = time.Millisecond
	atomic.StoreInt32(&h.inval, 0)
	u.MidiMsg(0x80 | 60<<8)
	if atomic.LoadInt32(&h.inval) == 0 {
		t.Fatal("ordinateur rapide : la touche doit s'éteindre tout de suite")
	}
}
