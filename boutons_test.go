package main

import (
	"encoding/binary"
	"math"
	"os"
	"path/filepath"
	"testing"
)

func probeWav(p string) {
	n := int(SR) * 3
	b := make([]byte, 44+n*2)
	copy(b, "RIFF")
	binary.LittleEndian.PutUint32(b[4:], uint32(36+n*2))
	copy(b[8:], "WAVEfmt ")
	binary.LittleEndian.PutUint32(b[16:], 16)
	binary.LittleEndian.PutUint16(b[20:], 1)
	binary.LittleEndian.PutUint16(b[22:], 1)
	binary.LittleEndian.PutUint32(b[24:], uint32(SR))
	binary.LittleEndian.PutUint32(b[28:], uint32(SR*2))
	binary.LittleEndian.PutUint16(b[32:], 2)
	binary.LittleEndian.PutUint16(b[34:], 16)
	copy(b[36:], "data")
	binary.LittleEndian.PutUint32(b[40:], uint32(n*2))
	for i := 0; i < n; i++ {
		t := float64(i) / SR
		v := 0.3*math.Sin(2*math.Pi*261.6*t) + 0.15*math.Sin(2*math.Pi*523.2*t) + 0.1*math.Sin(2*math.Pi*1046.4*t) + 0.08*math.Sin(2*math.Pi*2092.8*t)
		binary.LittleEndian.PutUint16(b[44+2*i:], uint16(int16(v*20000)))
	}
	os.WriteFile(p, b, 0644)
}

// chaque bouton du panneau RÉGLAGES change vraiment le son, sur un son intégré et sur un échantillon (WAV / SF2)
func TestBoutonsAgissent(t *testing.T) {
	wav := filepath.Join(t.TempDir(), "son.wav")
	probeWav(wav)
	type setup func(e *Engine)
	mk := func(kind string) *Engine {
		if kind == "builtin" {
			return eng(iGrand)
		}
		u, _, _ := newTestUI(t, "")
		u.loadSource(0, SrcCfg{Kind: "audio", File: wav, Name: "x"})
		waitLoaded(t, u, 0)
		u.eng.revAmt = 0
		return u.eng
	}
	play := func(e *Engine, vel int, f setup) ([]float64, []float64, []float64) {
		if f != nil {
			f(e)
		}
		e.NoteOn(60, vel, 1)
		a := run(e, 0.6)
		e.NoteOff(1)
		r := run(e, 1.5)
		return a[:int(SR)/20], a, r[int(SR)/2:]
	}
	hf := func(y []float64) float64 {
		d := make([]float64, len(y)-1)
		for i := range d {
			d[i] = y[i+1] - y[i]
		}
		return rms(d) / (rms(y) + 1e-12)
	}
	for _, kind := range []string{"builtin", "audio"} {
		ref0, refA, refR := play(mk(kind), 100, nil)
		lowA := func() []float64 { _, a, _ := play(mk(kind), 40, nil); return a }()
		check := func(name string, f setup, vel int, metric func(a0, a, r []float64) float64, base float64) {
			a0, a, r := play(mk(kind), vel, f)
			v := metric(a0, a, r)
			t.Logf("%-7s %-22s réf=%.4f réglé=%.4f", kind, name, base, v)
			if (base < 1e-4 && v < 1e-3) || (base >= 1e-4 && math.Abs(v/base-1) < 0.15) {
				t.Errorf("%s : le bouton %s ne change pas le son", kind, name)
			}
		}
		check("ATTAQUE max", func(e *Engine) { e.ch[0].P[pAttack] = 1 }, 100, func(a0, a, r []float64) float64 { return rms(a0) }, rms(ref0))
		check("RELÂCHEMENT max", func(e *Engine) { e.ch[0].P[pRelease] = 1 }, 100, func(a0, a, r []float64) float64 { return rms(r) }, rms(refR))
		check("DYNAMIQUE 0 (vél 40)", func(e *Engine) { e.ch[0].P[pDyn] = 0 }, 40, func(a0, a, r []float64) float64 { return rms(a) }, rms(lowA))
		check("CUTOFF 0.3 sans FILTRE", func(e *Engine) { e.ch[0].P[pCutoff] = 0.3 }, 100, func(a0, a, r []float64) float64 { return hf(a) }, hf(refA))
		check("CUTOFF 0.3 + FILTRE", func(e *Engine) { e.ch[0].P[pCutoff] = 0.3; e.ch[0].Filter = true }, 100, func(a0, a, r []float64) float64 { return hf(a) }, hf(refA))
		check("RÉSONANCE max + FILTRE", func(e *Engine) { e.ch[0].P[pCutoff] = 0.5; e.ch[0].P[pReso] = 1; e.ch[0].Filter = true }, 100, func(a0, a, r []float64) float64 { return rms(a) }, func() float64 {
			_, a, _ := play(mk(kind), 100, func(e *Engine) { e.ch[0].P[pCutoff] = 0.5; e.ch[0].Filter = true })
			return rms(a)
		}())
		check("BRILLANCE + FILTRE + MOD", func(e *Engine) {
			e.ch[0].P[pCutoff] = 0.4
			e.ch[0].P[pBright] = 1
			e.ch[0].Filter = true
			e.Control(1, 127)
		}, 100, func(a0, a, r []float64) float64 { return hf(a[int(SR)/4:]) }, func() float64 {
			_, a, _ := play(mk(kind), 100, func(e *Engine) { e.ch[0].P[pCutoff] = 0.4; e.ch[0].Filter = true; e.Control(1, 127) })
			return hf(a[int(SR)/4:])
		}())
		diff := func(x, y []float64) float64 {
			s := 0.0
			for i := range x {
				s += (x[i] - y[i]) * (x[i] - y[i])
			}
			return math.Sqrt(s/float64(len(x))) / (rms(y) + 1e-12)
		}
		_, a, _ := play(mk(kind), 100, func(e *Engine) { e.ch[0].P[pVib] = 1; e.ch[0].P[pRate] = 0.1 })
		_, b, _ := play(mk(kind), 100, func(e *Engine) { e.ch[0].P[pVib] = 1; e.ch[0].P[pRate] = 0.9 })
		dv := diff(func() []float64 {
			_, x, _ := play(mk(kind), 100, func(e *Engine) { e.ch[0].P[pVib] = 1 })
			return x
		}(), refA)
		if dv < 0.15 || diff(a, b) < 0.15 {
			t.Errorf("%s : VIBRATO / VITESSE sans effet (%.2f %.2f)", kind, dv, diff(a, b))
		}
		_, v, _ := play(mk(kind), 100, func(e *Engine) { e.ch[0].Vol = -12 })
		if g := 20 * math.Log10(rms(v)/rms(refA)); math.Abs(g+12) > 0.5 {
			t.Errorf("%s : VOLUME -12 dB donne %.2f dB", kind, g)
		}
		l, r := func() ([]float64, []float64) {
			e := mk(kind)
			e.ch[0].Pan = -1
			e.NoteOn(60, 100, 1)
			return runLR(e, 0.5)
		}()
		if rms(r) > rms(l)*0.05 {
			t.Errorf("%s : PAN à gauche, droite = %.3f", kind, rms(r))
		}
	}
}
