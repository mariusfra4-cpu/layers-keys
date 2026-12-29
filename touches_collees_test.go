package main

import (
	"path/filepath"
	"testing"
)

// Une touche lâchée ne reste jamais allumée, même si la file des messages MIDI a débordé
// (fenêtre du plugin fermée, écran bloqué un instant pendant qu'on joue molette / pitch bend).
func TestTouchesNeSeCollentPas(t *testing.T) {
	u, _, _ := newTestUI(t, filepath.Join(t.TempDir(), "c.json"))
	u.MidiFast(0x90 | 60<<8 | 100<<16)
	u.MidiFast(0x90 | 64<<8 | 100<<16)
	for i := 0; i < 5000; i++ { // la file déborde
		u.MidiFast(0xE0 | uint32(i&0x7F)<<8 | 64<<16)
	}
	u.MidiFast(0x80 | 60<<8)         // perdus dans la file pleine...
	u.MidiFast(0x90 | 64<<8 | 0<<16) // (note-on vélocité 0 = relâchée)
	u.DrainMidi()
	if u.counts[60] != 0 || u.counts[64] != 0 {
		t.Fatalf("touches restées allumées : do %d, mi %d", u.counts[60], u.counts[64])
	}
	u.updateChord()
	if u.chordLive {
		t.Fatal("aucune touche tenue : la barre d'accord doit être vide")
	}
	// une touche vraiment tenue reste allumée
	u.MidiFast(0x90 | 67<<8 | 90<<16)
	u.DrainMidi()
	if u.counts[67] != 1 {
		t.Fatalf("touche tenue : %d", u.counts[67])
	}
}
