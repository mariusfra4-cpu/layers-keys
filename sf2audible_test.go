package main

import (
	"os"
	"path/filepath"
	"testing"
)

// les sons SF2 muets (échantillon silencieux, sans échantillon, en ROM) ne sont pas gardés par l'analyse
func TestSonsMuetsRetires(t *testing.T) {
	samples := []tSample{
		{name: "Son", data: sine(440, 44000, 4000, 0.8), rate: 44000, pitch: 69},
		{name: "Silence", data: make([]int16, 4000), rate: 44000, pitch: 69},
		{name: "ROM", data: sine(440, 44000, 4000, 0.8), rate: 44000, pitch: 69, typ: 0x8001},
	}
	insts := []tInst{
		{"Son", []tZone{{gAmt(53, 0)}}},
		{"Silence", []tZone{{gAmt(53, 1)}}},
		{"Vide", []tZone{{gAmt(54, 1)}}},
		{"ROM", []tZone{{gAmt(53, 2)}}},
		{"Mixte", []tZone{{gRange(43, 0, 60), gAmt(53, 1)}, {gRange(43, 61, 127), gAmt(53, 0)}}},
	}
	presets := []tPreset{
		{"C082 Legato Saw", 0, 0, []tZone{{gAmt(41, 0)}}},
		{"Muet", 1, 0, []tZone{{gAmt(41, 1)}}},
		{"Sans echantillon", 2, 0, []tZone{{gAmt(41, 2)}}},
		{"En ROM", 3, 0, []tZone{{gAmt(41, 3)}}},
		{"Moitie", 4, 0, []tZone{{gAmt(41, 4)}}},
		{"Sans instrument", 5, 0, nil},
	}
	dir := t.TempDir()
	if err := os.WriteFile(filepath.Join(dir, "banque.sf2"), buildSF2(2, samples, insts, presets), 0o644); err != nil {
		t.Fatal(err)
	}
	// un SF2 entièrement muet : aucun son
	if err := os.WriteFile(filepath.Join(dir, "vide.sf2"), buildSF2(2, samples[1:2], insts[1:2], []tPreset{{"Rien", 0, 0, []tZone{{gAmt(41, 0)}}}}), 0o644); err != nil {
		t.Fatal(err)
	}
	got, err := scanLibrary(dir, nil)
	if err != nil {
		t.Fatal(err)
	}
	names := map[string]bool{}
	for _, s := range got {
		names[s.Name] = true
	}
	if len(got) != 2 || !names["C082 Legato Saw"] || !names["Moitie"] {
		t.Fatalf("sons gardés : %v", names)
	}
	if soundName("C082 Legato Saw") != "Legato Saw" {
		t.Fatal("nom propre")
	}
}

// une liste faite avant le tri des sons muets est analysée de nouveau au démarrage du logiciel
func TestAncienneListeReanalysee(t *testing.T) {
	dir := t.TempDir()
	cfg := filepath.Join(dir, "config.json")
	snd := filepath.Join(dir, "sons")
	os.MkdirAll(snd, 0o755)
	l := &Library{Version: 7, Dir: snd, Sounds: []LibSound{{Name: "Muet", File: filepath.Join(snd, "x.sf2"), Kind: "sf2"}}, Pads: defaultPadCfg()}
	if err := saveLibrary(libraryPath(cfg), l); err != nil {
		t.Fatal(err)
	}
	u, _, _ := newTestUI(t, cfg)
	u.libLoad()
	if !u.library().rescan {
		t.Fatal("pas marquée à réanalyser")
	}
	u.Tick()
	waitFor(t, func() bool { b, _ := u.libScanning(); return !b && len(u.library().Sounds) == 0 })
}
