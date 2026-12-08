package main

import (
	"fmt"
	"os"
	"path/filepath"
	"testing"
)

func hashI16(d []int16) uint64 {
	h := uint64(1469598103934665603)
	for _, v := range d {
		h = (h ^ uint64(uint16(v))) * 1099511628211
	}
	return h
}

// empreinte des sons d'un fichier : nom → régions (données, boucles, accord…)
func sf2Fingerprint(t *testing.T, p string) map[string]string {
	s, err := OpenSF2(p)
	if err != nil {
		t.Fatal(err)
	}
	defer s.Close()
	out := map[string]string{}
	for _, pr := range s.Presets() {
		regs, err := s.LoadPreset(pr.Index)
		if err != nil {
			t.Fatalf("%s : %v", pr.Name, err)
		}
		var b []string
		for _, r := range regs {
			// (la longueur totale n'est pas comparée : après la fin du son, le fichier réécrit met 46 points de silence)
			b = append(b, fmt.Sprintf("%d-%d %d-%d %v %v %v %d %d %d %d %d %v", r.KeyLo, r.KeyHi, r.VelLo, r.VelHi,
				r.Rate, r.Root, r.Tune, r.Start, r.End, r.LoopStart, r.LoopEnd, r.LoopMode, hashI16(r.Data[r.Start:r.End])))
		}
		out[fmt.Sprintf("%d:%d %s", pr.Bank, pr.Num, pr.Name)] = fmt.Sprint(b)
	}
	return out
}

// retirer un son d'un pack SF2 : il disparaît du fichier, les autres sons restent identiques
func TestRetirerUnSonDuPack(t *testing.T) {
	p := filepath.Join(t.TempDir(), "pack.sf2")
	os.WriteFile(p, testBank(), 0o644)
	before := sf2Fingerprint(t, p)
	st0, _ := os.Stat(p)
	n, err := sf2RemovePreset(p, 0, 1) // TestB
	if err != nil {
		t.Fatal(err)
	}
	after := sf2Fingerprint(t, p)
	if n != len(before)-1 || len(after) != n {
		t.Fatalf("sons : avant %d, après %d (renvoyé %d)", len(before), len(after), n)
	}
	for k := range after {
		if after[k] != before[k] {
			t.Fatalf("le son %s a changé", k)
		}
	}
	if _, ok := after["0:1 TestB"]; ok {
		t.Fatal("TestB est encore dans le fichier")
	}
	st1, _ := os.Stat(p)
	t.Logf("taille : %d → %d octets", st0.Size(), st1.Size())
	// on vide le pack : le dernier son renvoie 0 (le fichier sera effacé)
	for len(after) > 0 {
		s, _ := OpenSF2(p)
		pr := s.Presets()[0]
		s.Close()
		m, err := sf2RemovePreset(p, pr.Bank, pr.Num)
		if err != nil {
			t.Fatal(err)
		}
		if m == 0 {
			break
		}
		after = sf2Fingerprint(t, p)
		if len(after) != m {
			t.Fatalf("%d sons lus, %d attendus", len(after), m)
		}
		for k := range after {
			if after[k] != before[k] {
				t.Fatalf("le son %s a changé", k)
			}
		}
	}
}

// SF3 (échantillons compressés) : retirer un son garde l'autre intact
func TestRetirerUnSonSF3(t *testing.T) {
	raw, err := os.ReadFile("testdata/test.ogg")
	if err != nil {
		t.Skip("fichier Ogg de test absent")
	}
	b := buildSF2(3, []tSample{{name: "A", raw: raw, rate: 44100, pitch: 60, typ: 0x11}, {name: "B", raw: raw, rate: 44100, pitch: 64, typ: 0x11}},
		[]tInst{{"IA", []tZone{{gAmt(53, 0)}}}, {"IB", []tZone{{gAmt(53, 1)}}}},
		[]tPreset{{"PA", 0, 0, []tZone{{gAmt(41, 0)}}}, {"PB", 1, 0, []tZone{{gAmt(41, 1)}}}})
	p := filepath.Join(t.TempDir(), "pack.sf3")
	os.WriteFile(p, b, 0o644)
	before := sf2Fingerprint(t, p)
	if n, err := sf2RemovePreset(p, 0, 0); err != nil || n != 1 {
		t.Fatalf("retrait : %d %v", n, err)
	}
	after := sf2Fingerprint(t, p)
	if len(after) != 1 || after["0:1 PB"] != before["0:1 PB"] {
		t.Fatalf("PB a changé ou manque : %v", len(after))
	}
	st, _ := os.Stat(p)
	if st.Size() > int64(len(b))-int64(len(raw))/2 {
		t.Fatalf("l'échantillon de PA est resté dans le fichier (%d octets)", st.Size())
	}
}
