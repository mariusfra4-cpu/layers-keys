package main

import (
	"bytes"
	"math"
	"os"
	"path/filepath"
	"testing"
)

// makeDemo écrit un petit pack de test : un son sinusoïdal par preset.
func makeDemo(path string, names []string) error {
	var smpl bytes.Buffer
	var shdr, inst, ibag, igen, phdr, pbag, pgen bytes.Buffer
	rec := func(w *bytes.Buffer, vals ...interface{}) {
		for _, v := range vals {
			switch x := v.(type) {
			case uint16:
				var b [2]byte
				put16(b[:], x)
				w.Write(b[:])
			case uint32:
				var b [4]byte
				put32(b[:], x)
				w.Write(b[:])
			case []byte:
				w.Write(x)
			case byte:
				w.WriteByte(x)
			}
		}
	}
	name20 := func(s string) []byte { b := make([]byte, 20); copy(b, s); return b }
	for i, n := range names {
		pos := uint32(smpl.Len() / 2)
		freq := 440.0 * math.Pow(2, float64(i)/12)
		const ln = 22050
		for k := 0; k < ln; k++ {
			v := int16(12000 * math.Sin(2*math.Pi*freq*float64(k)/44100))
			rec(&smpl, uint16(v))
		}
		smpl.Write(make([]byte, 92))
		rec(&shdr, name20(n), pos, pos+ln, pos+1000, pos+ln-1000, uint32(44100), byte(69), byte(0), uint16(0), uint16(1))
		rec(&inst, name20(n), uint16(i))
		rec(&ibag, uint16(2*i), uint16(0))
		rec(&igen, uint16(54), uint16(1), uint16(53), uint16(i)) // boucle, échantillon
		rec(&phdr, name20(n), uint16(i), uint16(0), uint16(i), uint32(0), uint32(0), uint32(0))
		rec(&pbag, uint16(i), uint16(0))
		rec(&pgen, uint16(41), uint16(i))
	}
	n := len(names)
	rec(&shdr, name20("EOS"), uint32(0), uint32(0), uint32(0), uint32(0), uint32(0), byte(0), byte(0), uint16(0), uint16(0))
	rec(&inst, name20("EOI"), uint16(n))
	rec(&ibag, uint16(2*n), uint16(0))
	rec(&igen, uint16(0), uint16(0))
	rec(&phdr, name20("EOP"), uint16(0), uint16(0), uint16(n), uint32(0), uint32(0), uint32(0))
	rec(&pbag, uint16(n), uint16(0))
	rec(&pgen, uint16(0), uint16(0))
	info := append([]byte("INFO"), chunkBytes("ifil", []byte{2, 0, 1, 0})...)
	info = append(info, chunkBytes("INAM", []byte("Demo Pack\x00"))...)
	sdta := append([]byte("sdta"), chunkBytes("smpl", smpl.Bytes())...)
	pd := [][]byte{[]byte("pdta"), chunkBytes("phdr", phdr.Bytes()), chunkBytes("pbag", pbag.Bytes()),
		chunkBytes("pmod", make([]byte, 10)), chunkBytes("pgen", pgen.Bytes()), chunkBytes("inst", inst.Bytes()),
		chunkBytes("ibag", ibag.Bytes()), chunkBytes("imod", make([]byte, 10)), chunkBytes("igen", igen.Bytes()),
		chunkBytes("shdr", shdr.Bytes())}
	body := bytes.Join([][]byte{[]byte("sfbk"), chunkBytes("LIST", info), chunkBytes("LIST", sdta), chunkBytes("LIST", bytes.Join(pd, nil))}, nil)
	return os.WriteFile(path, chunkBytes("RIFF", body), 0o644)
}

var demoNames = []string{"GFX 4 PAD Shimmer", "Piano 2", "C082_Warm_Pad by Neto", "Rhodes Worship", "Strings Ensemble", "Organ B3 Full"}

// LAYERSPACK_DEMO=chemin : écrit le pack de démonstration (utilisé par le test Windows)
func TestMakeDemoFile(t *testing.T) {
	if p := os.Getenv("LAYERSPACK_DEMO"); p != "" {
		if err := makeDemo(p, demoNames); err != nil {
			t.Fatal(err)
		}
	}
}

// LAYERSPACK_CHECK=chemin:nom : le premier son du pack doit porter ce nom (vérifie l'essai de la fenêtre)
func TestCheckSaved(t *testing.T) {
	path, want := os.Getenv("LAYERSPACK_CHECK"), os.Getenv("LAYERSPACK_CHECK_NAME")
	if path == "" {
		t.Skip()
	}
	p, err := Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer p.Close()
	for _, s := range p.Presets {
		t.Logf("son : %q", s.Name())
	}
	if len(p.Presets) == 0 || p.Presets[0].Name() != want {
		t.Fatalf("premier son %q, attendu %q", p.Presets[0].Name(), want)
	}
	if _, err := os.Stat(BackupPath(path)); err != nil {
		t.Fatalf("pas de copie de sécurité")
	}
}

func TestDemoPack(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "Demo Pack.sf2")
	if err := makeDemo(path, demoNames); err != nil {
		t.Fatal(err)
	}
	p, err := Open(path)
	if err != nil {
		t.Fatal(err)
	}
	if len(p.Presets) != len(demoNames) || p.Presets[1].Name() != "Piano 2" {
		t.Fatalf("lecture : %d sons", len(p.Presets))
	}
	ref, err := p.Preview(p.Presets[3])
	if err != nil {
		t.Fatal(err)
	}
	// renommer + retirer + enregistrer sur place, deux fois (la copie de sécurité reste l'original)
	p.Presets[0].SetName("Pad Shimmer")
	p.Remove(map[*Preset]bool{p.Presets[1]: true})
	if err := p.Write(path, p.Presets); err != nil {
		t.Fatal(err)
	}
	if len(p.Presets) != 5 || p.Dirty {
		t.Fatalf("après enregistrement : %d sons", len(p.Presets))
	}
	p.Remove(map[*Preset]bool{p.Presets[0]: true})
	if err := p.Write(path, p.Presets); err != nil {
		t.Fatal(err)
	}
	b, err := Open(BackupPath(path))
	if err != nil || len(b.Presets) != len(demoNames) {
		t.Fatalf("copie de sécurité : %v", err)
	}
	b.Close()
	if p.Presets[1].Name() != "Rhodes Worship" {
		t.Fatalf("ordre : %q", p.Presets[1].Name())
	}
	got, _ := p.Preview(p.Presets[1])
	if !bytes.Equal(ref, got) {
		t.Fatal("le son a changé")
	}
	if n, err := p.ExtractEach(filepath.Join(dir, "x"), p.Presets); err != nil || n != 4 {
		t.Fatal(n, err)
	}
	p.Close()
}
