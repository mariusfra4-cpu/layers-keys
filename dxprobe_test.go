package main

import "testing"

// sons DX / FM : toujours dans PIANO ÉLEC., quel que soit le pack (sauf une basse DX, qui reste une basse)
func TestDXSoundsInEPiano(t *testing.T) {
	names := []string{"DX7 E.Piano 1", "DX EP", "DX-7 Rhodes", "Dx7EP", "Full Tine DX", "Bright DX", "DX Piano", "FM EP",
		"E.P. DX", "DX7 Bell EP", "Yamaha DX7", "DX Keys", "TX81Z EP", "FM Piano 80s", "DX Ballad"}
	for _, f := range []struct {
		file    string
		presets int
	}{{"/sons/DX.sf2", 1}, {"/sons/Piano Pack.sf2", 4}, {"/sons/Worship Keys.sf2", 24}, {"/sons/Synth Collection.sf2", 12}} {
		for _, n := range names {
			if got := libCat(n, f.file, true, 0, 0, f.presets, nil); got != catEPiano {
				t.Errorf("%q dans %s rangé dans %s (attendu PIANO ÉLEC.)", n, f.file, catNames[got])
			}
		}
		if got := libCat("Lately Bass DX", f.file, true, 0, 0, f.presets, nil); got != catBass {
			t.Errorf("Lately Bass DX dans %s : %s (attendu BASSE)", f.file, catNames[got])
		}
	}
}
