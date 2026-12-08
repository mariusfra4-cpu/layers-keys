package main

import (
	"bytes"
	"crypto/sha256"
	"io"
	"os"
	"path/filepath"
	"testing"
)

// vrais packs : LAYERSPACK_PACKS=chemin1:chemin2 (le test est ignoré sinon)
func realPacks(t *testing.T) []string {
	var out []string
	for _, p := range filepath.SplitList(os.Getenv("LAYERSPACK_PACKS")) {
		if _, err := os.Stat(p); err == nil {
			out = append(out, p)
		}
	}
	if len(out) == 0 {
		t.Skip("aucun pack de test")
	}
	return out
}

func copyTo(t *testing.T, src, dir string) string {
	dst := filepath.Join(dir, filepath.Base(src))
	a, _ := os.Open(src)
	defer a.Close()
	b, _ := os.Create(dst)
	io.Copy(b, a)
	b.Close()
	return dst
}

func fp(t *testing.T, p *Pack, pr *Preset) [32]byte {
	w, err := p.Preview(pr)
	if err != nil {
		return sha256.Sum256([]byte("err:" + err.Error()))
	}
	return sha256.Sum256(w)
}

func TestRealPacks(t *testing.T) {
	for _, src := range realPacks(t) {
		t.Run(filepath.Base(src), func(t *testing.T) {
			dir := t.TempDir()
			path := copyTo(t, src, dir)
			p, err := Open(path)
			if err != nil {
				t.Fatal(err)
			}
			n0 := len(p.Presets)
			ref := map[int][32]byte{}
			names := map[int]string{}
			for _, s := range p.Presets {
				ref[s.Orig] = fp(t, p, s)
				names[s.Orig] = s.Name()
			}
			// retirer un son sur trois, renommer le premier gardé, enregistrer
			rm := map[*Preset]bool{}
			for i, s := range p.Presets {
				if i%3 == 1 {
					rm[s] = true
				}
			}
			p.Remove(rm)
			p.Presets[0].SetName("Grand Piano Église 123456")
			names[p.Presets[0].Orig] = p.Presets[0].Name()
			kept := len(p.Presets)
			st0, _ := os.Stat(path)
			if err := p.Write(path, p.Presets); err != nil {
				t.Fatal(err)
			}
			st1, _ := os.Stat(path)
			if st1.Size() >= st0.Size() {
				t.Errorf("le pack n'a pas maigri : %d → %d", st0.Size(), st1.Size())
			}
			if _, err := os.Stat(BackupPath(path)); err != nil {
				t.Errorf("pas de copie de sécurité")
			}
			p.Close()
			q, err := Open(path)
			if err != nil {
				t.Fatal(err)
			}
			defer q.Close()
			if len(q.Presets) != kept {
				t.Fatalf("%d sons au lieu de %d", len(q.Presets), kept)
			}
			if q.Presets[0].Name() != "Grand Piano Église" {
				t.Errorf("nom : %q", q.Presets[0].Name())
			}
			// les sons gardés sonnent exactement pareil
			orig, _ := Open(src)
			defer orig.Close()
			diff := 0
			for i, s := range q.Presets {
				o := orig.Presets[(i/2)*3+(i%2)*2] // ordre conservé : 0,2,3,5,6…
				if o.Prog() != s.Prog() || o.Bank() != s.Bank() {
					t.Fatalf("ordre : %d", i)
				}
				if fp(t, q, s) != ref[o.Orig] {
					diff++
					t.Errorf("son %q différent", s.Name())
				}
			}
			t.Logf("%s : %d → %d sons, %d → %d octets, %d différences", filepath.Base(src), n0, kept, st0.Size(), st1.Size(), diff)
			// extraire
			n, err := q.ExtractEach(filepath.Join(dir, "x"), q.Presets[:3])
			if err != nil || n != 3 {
				t.Fatal(n, err)
			}
			one := filepath.Join(dir, "un"+q.Ext())
			if err := q.Write(one, q.Presets[1:4]); err != nil {
				t.Fatal(err)
			}
			e, err := Open(one)
			if err != nil || len(e.Presets) != 3 {
				t.Fatal(err)
			}
			for i, s := range e.Presets {
				if fp(t, e, s) != fp(t, q, q.Presets[1+i]) {
					t.Errorf("extrait %d différent", i)
				}
			}
			e.Close()
		})
	}
}

func TestNames(t *testing.T) {
	for in, want := range map[string]string{
		"GFX 4 PAD Shimmer": "PAD Shimmer", "C082_Warm_Pad by Neto": "Warm Pad", "Piano 2": "Piano 2",
	} {
		if g := CleanName(in); g != want {
			t.Errorf("%q → %q (attendu %q)", in, g, want)
		}
	}
	if g := NumberedName("Worship Keys Pack Deluxe", 3, 12); g != "Worship Keys Pack 03" || len(g) > 20 {
		t.Errorf("%q", g)
	}
	var p Preset
	p.it.head = make([]byte, 38)
	p.SetName("ééééééééééé") // 22 octets → coupé à 10 lettres
	if p.Name() != "éééééééééé" || !bytes.Equal(p.it.head[20:22], []byte{0, 0}) {
		t.Errorf("%q", p.Name())
	}
}
