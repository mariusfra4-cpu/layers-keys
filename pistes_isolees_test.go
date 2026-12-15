package main

// Chaque piste a ses propres réglages : toucher la piste 1 (potards, filtre, pédale, HOLD, octave, transpo, volume,
// pan, zone, molette, aftertouch, EQ et effets) ne doit jamais changer le son de la piste 2.

import (
	"math"
	"math/rand"
	"testing"
)

// rend la piste 2 seule (piste 1 coupée) et renvoie une empreinte de son
func pisteDeuxSeule(t *testing.T, src SrcCfg, mod func(u *UI, e *Engine)) float64 {
	u, _, e := newTestUI(t, "")
	u.loadSource(0, src)
	u.loadSource(1, src)
	waitLoaded(t, u, 0)
	waitLoaded(t, u, 1)
	u.applyFX()
	u.with(func() { e.ch[0].Mute = true })
	if mod != nil {
		mod(u, e)
	}
	e.ch[0].Mute = true
	rand.Seed(7)
	notes := []int{48, 60, 64, 67, 72}
	for _, n := range notes {
		e.NoteOn(n, 100, 1000+n)
	}
	l := make([]int16, 2*512)
	s := 0.0
	for k := 0; k < 40; k++ {
		if k == 20 {
			for _, n := range notes {
				e.NoteOff(1000 + n)
			}
		}
		e.Render(l)
		for i, v := range l {
			s += float64(v) * float64(v) * (1 + float64(i%7)) // sensible au timbre et au panoramique
		}
	}
	return math.Sqrt(s)
}

func TestChaquePisteSonReglage(t *testing.T) {
	srcs := []SrcCfg{{Kind: "builtin", Builtin: iGrand}, {Kind: "builtin", Builtin: 2}, {Kind: "builtin", Builtin: 3}}
	mods := map[string]func(u *UI, e *Engine){}
	for k := 0; k < nParam; k++ {
		k := k
		mods["param "+paramNames[k]] = func(u *UI, e *Engine) {
			v := 0.05
			if paramDefault[k] < 0.5 {
				v = 0.95
			}
			u.with(func() { e.ch[0].P[k] = v })
		}
	}
	mods["filtre off"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].Filter = !e.ch[0].Filter }) }
	mods["pédale"] = func(u *UI, e *Engine) { e.SetPedalAware(0, false) }
	mods["hold"] = func(u *UI, e *Engine) { e.SetHold(0, true) }
	mods["octave"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].Oct = 2 }) }
	mods["transpo"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].Trans = 5 }) }
	mods["volume"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].Vol = -30 }) }
	mods["pan"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].Pan = -1 }) }
	mods["zone"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].KeyLo, e.ch[0].KeyHi = 0, 59 }) }
	mods["modfx"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].ModFX = !e.ch[0].ModFX }) }
	mods["aftertouch"] = func(u *UI, e *Engine) { u.with(func() { e.ch[0].AT = !e.ch[0].AT }) }
	fxs := map[string]func(c *FXCfg){
		"EQ":     func(c *FXCfg) { c.EQ.On = true; c.EQ.LP = 2500; c.EQ.HP = 300; c.EQ.P1.G = 12 },
		"comp":   func(c *FXCfg) { c.Comp.On = true; c.Comp.Thresh = -40 },
		"chorus": func(c *FXCfg) { c.Chorus.On = true; c.Chorus.Mix = 1 },
		"delay":  func(c *FXCfg) { c.Delay.On = true; c.Delay.Mix = 1 },
		"trem":   func(c *FXCfg) { c.Trem.On = true; c.Trem.Depth = 1 },
		"leslie": func(c *FXCfg) { c.Leslie.On = true },
	}
	for n, f := range fxs {
		f := f
		mods["effet "+n] = func(u *UI, e *Engine) { u.fxSetAt(0, f) }
	}
	for _, src := range srcs {
		ref := pisteDeuxSeule(t, src, nil)
		ref2 := pisteDeuxSeule(t, src, nil)
		if math.Abs(ref-ref2) > 1e-6*ref {
			t.Fatalf("son %d : rendu non reproductible (%.0f / %.0f)", src.Builtin, ref, ref2)
		}
		for name, m := range mods {
			got := pisteDeuxSeule(t, src, m)
			if d := math.Abs(got-ref) / ref; d > 1e-6 {
				t.Errorf("son %d : « %s » sur la piste 1 change la piste 2 (%.4f %%)", src.Builtin, name, 100*d)
			}
		}
	}
}

func TestChaquePisteControle(t *testing.T) {
	src := SrcCfg{Kind: "builtin", Builtin: iGrand}
	ref := pisteDeuxSeule(t, src, nil)
	got := pisteDeuxSeule(t, src, func(u *UI, e *Engine) { u.with(func() { e.ch[1].P[pCutoff] = 0.3 }) })
	got2 := pisteDeuxSeule(t, src, func(u *UI, e *Engine) { u.fxSetAt(1, func(c *FXCfg) { c.EQ.On = true; c.EQ.LP = 2500 }) })
	// contre-épreuve : un réglage sur la piste 2 elle-même doit bien se voir (sinon le test ne prouverait rien)
	if got > 0.9*ref || math.Abs(got2-ref) < 1e-6*ref {
		t.Fatalf("la mesure ne voit pas les réglages de la piste 2 : %.0f → cutoff %.0f, EQ %.0f", ref, got, got2)
	}
}
