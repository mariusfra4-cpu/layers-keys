package main

import (
	"math"
	"testing"
)

// La Panique doit tout faire taire : notes, mais aussi réverbération et échos.
func TestPaniqueCoupeLaReverb(t *testing.T) {
	e := NewEngine()
	e.SetSource(0, builtinSource{iGrand}, "P", "x")
	l := make([]float32, 128)
	r := make([]float32, 128)
	for n := 40; n < 80; n += 3 {
		e.NoteOn(n, 127, n)
	}
	for b := 0; b < 50; b++ {
		e.RenderF(l, r)
	}
	e.Panic()
	for b := 0; b < 20; b++ { // ~50 ms
		e.RenderF(l, r)
	}
	pk := 0.0
	for b := 0; b < 40; b++ {
		e.RenderF(l, r)
		for i := range l {
			pk = math.Max(pk, math.Max(math.Abs(float64(l[i])), math.Abs(float64(r[i]))))
		}
	}
	if pk > 1e-6 {
		t.Fatalf("encore du son après la Panique : crête %.5f", pk)
	}
}
