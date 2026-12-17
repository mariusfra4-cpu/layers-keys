package main

// Memo : un petit dessin (bouton rotatif…) déjà fait est recopié au lieu d'être recalculé.
// La clé décrit ce qui est dessiné ; une empreinte du fond vérifie que le dessous n'a pas changé.
// Le dessin ne doit contenir ni texte ni zone cliquable (seulement des pixels).

import "math"

type memoEnt struct {
	key            uint64
	x0, y0, x1, y1 int
	pix            []uint32
}

const memoMax = 400 // au-delà, on vide (changement d'écran)

func hmix(h, v uint64) uint64 { return (h ^ v) * 1099511628211 }

func hf(h uint64, f float64) uint64 { return hmix(h, math.Float64bits(f)) }

func (c *Canvas) Memo(slot string, key uint64, x, y, w, h int, draw func()) {
	x0, y0, x1, y1 := c.px(x), c.px(y), c.px(x+w), c.px(y+h)
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		draw()
		return
	}
	k := hmix(key, uint64(c.PW)<<32|uint64(c.PH))
	k = hmix(k, uint64(look.theme)<<8|uint64(look.text))
	if c.NoTheme {
		k = hmix(k, 1)
	}
	// empreinte du fond (un point sur quelques-uns)
	for py := y0; py < y1; py += 3 {
		row := c.Pix[py*c.PW+x0 : py*c.PW+x1]
		for i := py % 3; i < len(row); i += 3 {
			k = hmix(k, uint64(row[i]))
		}
	}
	W := x1 - x0
	if e := c.memo[slot]; e != nil && e.key == k && e.x0 == x0 && e.y0 == y0 && e.x1 == x1 && e.y1 == y1 {
		for py := y0; py < y1; py++ {
			copy(c.Pix[py*c.PW+x0:py*c.PW+x1], e.pix[(py-y0)*W:(py-y0)*W+W])
		}
		return
	}
	draw()
	if c.memo == nil || len(c.memo) > memoMax {
		c.memo = map[string]*memoEnt{}
	}
	e := c.memo[slot]
	if e == nil {
		e = &memoEnt{}
		c.memo[slot] = e
	}
	n := W * (y1 - y0)
	if cap(e.pix) < n {
		e.pix = make([]uint32, n)
	}
	e.pix = e.pix[:n]
	for py := y0; py < y1; py++ {
		copy(e.pix[(py-y0)*W:(py-y0)*W+W], c.Pix[py*c.PW+x0:py*c.PW+x1])
	}
	e.key, e.x0, e.y0, e.x1, e.y1 = k, x0, y0, x1, y1
}

func b2i(b bool) int {
	if b {
		return 1
	}
	return 0
}
