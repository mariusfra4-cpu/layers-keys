package main

import (
	"math"
	"testing"
)

// règles automatiques : Leslie seulement sur l'orgue, ouverture sur le pad, modulation normale ailleurs
func TestReglesAuto(t *testing.T) {
	u, _, e := newTestUI(t, "")
	set := func(i int, name, file string, prog int) {
		u.srcCfg[i] = SrcCfg{Kind: "sf2", Name: name, File: file, Prog: prog}
		u.autoApply(i)
	}
	set(0, "Church Organ", "/s/Organ.sf2", 19)
	set(1, "Warm Pad", "/s/Pads.sf2", 89)
	set(2, "Saw Lead", "/s/Leads.sf2", 81)
	set(3, "Grand Piano", "/s/Piano.sf2", 0)
	set(4, "Strings Ensemble", "/s/Strings.sf2", 48)
	if !u.fxAt(0).Leslie.On || u.fxAt(1).Leslie.On || u.fxAt(3).Leslie.On {
		t.Fatal("Leslie : seulement sur l'orgue")
	}
	if !e.ch[1].ModFX || e.ch[0].ModFX || e.ch[2].ModFX || e.ch[3].ModFX {
		t.Fatal("ouverture : seulement sur le pad")
	}
	for _, i := range []int{2, 3, 4} {
		if r := wheelRoleOf(u.trackFamily(i)); r != wheelVibrato {
			t.Fatalf("piste %d : la molette doit agir normalement (modulation), rôle %d", i, r)
		}
	}
	if !e.ch[1].AT || !e.ch[2].AT || e.ch[3].AT {
		t.Fatal("aftertouch automatique")
	}
	// le pad change de famille → le Leslie s'éteint, l'orgue chargé ailleurs l'allume
	set(0, "Warm Pad", "/s/Pads.sf2", 89)
	if u.fxAt(0).Leslie.On || !e.ch[0].ModFX {
		t.Fatal("changement de son : règles non mises à jour")
	}
}

// pad : molette à zéro = son d'origine exact ; molette en haut = plus d'aigus (jamais moins), sans vibrato
func TestPadOuverture(t *testing.T) {
	e := NewEngine()
	e.SetWheelMode(1, true)
	ch := e.ch[0]
	ch.ModFX = true
	ch.AT = false
	sig := func() []float64 {
		b := make([]float64, 4096)
		for i := range b {
			b[i] = 0.5*math.Sin(2*math.Pi*220*float64(i)/SR) + 0.1*math.Sin(2*math.Pi*5000*float64(i)/SR)
		}
		return b
	}
	hf := func(s []float64) float64 {
		v := 0.0
		for i := 1; i < len(s); i++ {
			d := s[i] - s[i-1]
			v += d * d
		}
		return math.Sqrt(v)
	}
	ref := sig()
	b := &vbase{ch: ch}
	e.modS = 0
	x := sig()
	e.padOpen(b, x)
	for i := range x {
		if x[i] != ref[i] {
			t.Fatalf("molette à zéro : le pad est modifié (échantillon %d)", i)
		}
	}
	b = &vbase{ch: ch}
	e.modS = 1
	x = sig()
	e.padOpen(b, x)
	if hf(x) < hf(ref)*1.5 {
		t.Fatalf("molette en haut : le pad ne s'ouvre pas (%.2f / %.2f)", hf(x), hf(ref))
	}
	if e.vibWheel(ch) != 0 {
		t.Fatal("pad : pas de vibrato à la molette")
	}
	ch.ModFX = false
	if e.vibWheel(ch) != 1 {
		t.Fatal("autres sons : la molette doit faire la modulation normale")
	}
}

// un son rangé dans une rangée de la bibliothèque prend l'icône (et les règles) de cette rangée
func TestIconeDeLaRangee(t *testing.T) {
	u, _, e := newTestUI(t, "")
	snd := LibSound{Name: "Sweeper", File: "/s/Sweeper.sf2", Kind: "sf2", Cat: catPad}
	u.libs.mu.Lock()
	u.libs.lib = &Library{Sounds: []LibSound{snd}}
	u.libs.mu.Unlock()
	u.srcCfg[0] = snd.src()
	u.autoSync()
	if u.trackIcon(0) != icCloud || !e.ch[0].ModFX {
		t.Fatalf("rangée PAD : icône %d, ouverture %v", u.trackIcon(0), e.ch[0].ModFX)
	}
	snd.Cat = catOrgan // glissé dans la rangée ORGUE
	u.libs.mu.Lock()
	u.libs.lib = &Library{Sounds: []LibSound{snd}}
	u.libs.mu.Unlock()
	u.autoSync()
	if u.trackIcon(0) != icOrgan || e.ch[0].ModFX || !u.fxAt(0).Leslie.On {
		t.Fatal("rangée ORGUE : icône ou règles non mises à jour")
	}
	snd.Cat, snd.Name = catBrass, "Sweet Flute"
	u.libs.mu.Lock()
	u.libs.lib = &Library{Sounds: []LibSound{snd}}
	u.libs.mu.Unlock()
	u.srcCfg[0] = snd.src()
	if u.trackIcon(0) != icWind {
		t.Fatal("flûte dans les cuivres : icône de flûte")
	}
}

// noms propres : sans « Timbre » ni signature de l'auteur
func TestNomsSansTimbreNiAuteur(t *testing.T) {
	for in, want := range map[string]string{
		"Hillsong Pad Timbr":     "Hillsong Pad",
		"Warm Pad by Neto":       "Warm Pad",
		"Strings (by JB Praise)": "Strings",
		"Stand By Me Piano":      "Stand By Me Piano",
		"By Night Pad":           "By Night Pad",
		"Grand Piano":            "Grand Piano",
		"Contact Grandeur":       "Grandeur",
		"Grandeur Contact":       "Grandeur",
		"Kontakt Warm Pad":       "Warm Pad",
		"Strings (Kontakt)":      "Strings",
		"Contact - Soft Piano":   "Soft Piano",
		"VP Soft Pad S90 by":     "VP Soft Pad S90",
		"Warm Pad (by)":          "Warm Pad",
		"GFX 4 PAD Shimmer":      "PAD Shimmer",
		"GFX 5 Pad Pacific 3s":   "Pad Pacific 3s",
		"GFX 6 PAD VOXAN3":       "PAD VOXAN3",
		"GFX_12_Bell":            "Bell",
		"Pad GFX":                "Pad",
		"Stand By":               "Stand By",
	} {
		if got := soundName(in); got != want {
			t.Errorf("%q → %q, attendu %q", in, got, want)
		}
	}
}
