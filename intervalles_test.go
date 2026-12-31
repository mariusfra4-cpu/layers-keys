package main

import "testing"

// la ligne sous l'accord nomme l'intervalle de deux notes ; en anglais, à l'anglo-saxonne
func TestNomsIntervalles(t *testing.T) {
	defer SetLang(langFR)
	for _, c := range []struct {
		d      int
		fr, en string
	}{{0, "UNISSON", "UNISON"}, {4, "TIERCE MAJEURE", "MAJOR 3RD"}, {6, "QUINTE DIMINUÉE (TRITON)", "DIMINISHED 5TH (TRITONE)"},
		{7, "QUINTE JUSTE", "PERFECT 5TH"}, {12, "OCTAVE", "OCTAVE"}, {14, "NEUVIÈME MAJEURE", "MAJOR 9TH"},
		{18, "ONZIÈME AUGMENTÉE", "AUGMENTED 11TH"}, {21, "TREIZIÈME MAJEURE", "MAJOR 13TH"}, {24, "DOUBLE OCTAVE", "DOUBLE OCTAVE"},
		{28, "DIXIÈME MAJEURE", "MAJOR 10TH"}} {
		SetLang(langFR)
		if got := T(intervalName(c.d)); got != c.fr {
			t.Errorf("%d demi-tons : %q, attendu %q", c.d, got, c.fr)
		}
		SetLang(langEN)
		if got := T(intervalName(c.d)); got != c.en {
			t.Errorf("%d semitones: %q, want %q", c.d, got, c.en)
		}
	}
	u, _, _ := newTestUI(t, "")
	u.counts[60], u.counts[64] = 1, 1
	u.updateChord()
	SetLang(langFR)
	if p := u.chordPills(); len(p) != 1 || p[0].s != "TIERCE MAJEURE" {
		t.Errorf("Do + Mi : %v", p)
	}
}

// Paramètres › Jeu au clavier : les intervalles peuvent être masqués
func TestIntervallesMasques(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	u.cfg.NoIntervals = false // JB Layer : masqués par défaut, affichés ici
	u.counts[60], u.counts[64] = 1, 1
	c := NewCanvas(WinW, WinH)
	u.Draw(c)
	has := func() bool {
		for _, tc := range c.AllTexts {
			if tc.S == "TIERCE MAJEURE" {
				return true
			}
		}
		return false
	}
	if !has() {
		t.Fatal("l'intervalle n'est pas affiché")
	}
	u.cfg.NoIntervals = true
	c.Texts, c.AllTexts = c.Texts[:0], c.AllTexts[:0]
	u.Draw(c)
	if has() {
		t.Fatal("l'intervalle est encore affiché alors qu'il est masqué")
	}
}
