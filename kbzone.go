package main

import (
	"math"
	"time"
)

// Clavier de l'écran (88 touches) et zone jouée par le clavier MIDI (Do1 à Do6 par défaut).

const zoneLo, zoneHi = 36, 96 // zone de base du clavier MIDI (61 touches)

func (u *UI) kbShift() int { return 12 * u.eng.octave }

// lit : la touche n de l'écran sonne en ce moment (notes jouées décalées de l'octave du clavier)
func (u *UI) lit(n int) bool {
	m := n - u.kbShift()
	return m >= 0 && m < 128 && u.counts[m] > 0
}

func (u *UI) inZone(n int) bool {
	s := u.kbShift()
	return n >= zoneLo+s && n <= zoneHi+s
}

// mouseKey : touche cliquée à l'écran, ramenée à la note jouée (le moteur ajoute l'octave du clavier)
func (u *UI) mouseKey(x, y int) int {
	k := u.keyAt(x, y)
	if k < 0 {
		return -1
	}
	return k - u.kbShift()
}

// trait doré au-dessus des touches jouées par le clavier MIDI
func (u *UI) drawZoneLine(c *Canvas) {
	s := u.kbShift()
	if a, ok := u.whiteX[zoneLo+s]; ok {
		b := u.whiteX[zoneHi+s] + whiteW
		c.RRect(float64(a), float64(kbY-3), float64(b-a-1), 2, 1, 0xc9d3df|rawCol, 0.55)
	}
}

// drawLitNames : le nom de chaque note jouée, sur sa touche
func (u *UI) drawLitNames(c *Canvas) {
	all := u.cfg.KeyNames == 2
	if u.cfg.KeyNames == 1 {
		return
	}
	for n := lowNote; n <= highNote; n++ {
		lit := u.lit(n)
		if !lit && !all {
			continue
		}
		name := u.namer.nm(n%12, false)
		if all && n%12 == 0 && !lit {
			name = u.noteName(n) // les Do gardent leur numéro d'octave
		}
		if x, ok := u.whiteX[n]; ok {
			col := uint32(0x10141c)
			if !lit {
				col = 0x6d665a
			}
			c.Text(x-6, kbY+whiteH-30, whiteW+11, 14, name, fontXs, col|rawCol, 1)
			continue
		}
		for _, b := range u.blacks {
			if b.note != n {
				continue
			}
			if lit && !all {
				c.Text(b.r.x-6, b.r.y+b.r.h+4, b.r.w+12, 14, name, fontXs, 0x10141c|rawCol, 1)
			} else if lit { // toutes les touches : en haut de la touche noire, comme les autres
				c.Text(b.r.x-4, b.r.y+4, b.r.w+8, 12, name, fontXs, 0x10141c|rawCol, 1)
			} else { // toutes les touches : le nom en clair, en haut de la touche noire
				c.Text(b.r.x-4, b.r.y+4, b.r.w+8, 12, name, fontXs, 0x9aa6ba|rawCol, 1)
			}
		}
	}
}

// ---------------------------------------------------------------- toucher : la touche s'enfonce et remonte avec poids

const (
	keyDownDur  = 28 * time.Millisecond  // la touche descend vite sous le doigt
	keyUpDecay  = 95 * time.Millisecond  // remontée amortie…
	keyUpPeriod = 170 * time.Millisecond // …avec un petit rebond (la touche « vibre » en revenant)
	keyUpDur    = 420 * time.Millisecond
)

type keyMotion struct {
	down  bool
	t     time.Time // dernier appui ou dernier relâchement
	fromD float64   // enfoncement au moment du relâchement
}

// keyDepth : enfoncement de la touche n (0 = au repos, 1 = au fond) ; anim = encore en mouvement
func (u *UI) keyDepth(n int, now time.Time) (d float64, anim bool) {
	m := &u.keyMot[n]
	el := now.Sub(m.t)
	if m.down {
		if el >= keyDownDur {
			return 1, false
		}
		k := float64(el) / float64(keyDownDur)
		return 1 - (1-k)*(1-k), true
	}
	if m.t.IsZero() || el >= keyUpDur {
		return 0, false
	}
	tt := float64(el)
	d = m.fromD * math.Exp(-tt/float64(keyUpDecay)) * math.Cos(2*math.Pi*tt/float64(keyUpPeriod))
	if d < 0 {
		d = 0 // la touche ne monte pas plus haut que le repos
	}
	return d, true
}

// keysMotion : repère les touches appuyées ou lâchées depuis la dernière image ; renvoie une empreinte de l'état
func (u *UI) keysMotion() uint64 {
	now := u.now()
	h := uint64(1469598103934665603)
	u.kbAnim = false
	for n := lowNote; n <= highNote; n++ {
		m := &u.keyMot[n]
		on := u.lit(n)
		if on != m.down {
			if !on {
				m.fromD, _ = u.keyDepth(n, now)
			}
			m.down, m.t = on, now
		}
		d, anim := u.keyDepth(n, now)
		if anim {
			u.kbAnim = true
		}
		if d > 0 {
			h = hmix(h, uint64(n)<<8|uint64(d*24))
		}
	}
	return h
}

// drawTrackBands : au-dessus du clavier, une bande à la couleur de chaque piste qui joue,
// sur la plage de touches de la piste (tout le clavier sans split). Les bandes se touchent.
func (u *UI) drawTrackBands(c *Canvas) {
	if u.cfg.KbBandsOff || len(u.whites) == 0 {
		return
	}
	x0 := u.whiteX[u.whites[0]]
	x1 := u.whiteX[u.whites[len(u.whites)-1]] + whiteW - 1
	xOf := func(n int, right bool) int {
		if x, ok := u.whiteX[n]; ok {
			if right {
				return x + whiteW - 1
			}
			return x
		}
		for _, b := range u.blacks {
			if b.note == n {
				if right {
					return b.r.x + b.r.w
				}
				return b.r.x
			}
		}
		if right {
			return x1
		}
		return x0
	}
	n := 0
	for i := 0; i < nCh; i++ {
		src, _, _ := u.eng.ChInfo(i)
		if !((src == nil && u.srcCfg[i].Kind == "") || u.eng.ch[i].Mute) {
			n++
		}
	}
	if n == 0 {
		return
	}
	area := kbY - 17 - kbFrameTop - 2
	bh := clamp(area/n, 3, 6)
	y := kbY - 17 - bh*n // les bandes se touchent et finissent juste au-dessus du couvercle
	for i := 0; i < nCh; i++ {
		ch := u.eng.ch[i]
		src, _, _ := u.eng.ChInfo(i)
		if (src == nil && u.srcCfg[i].Kind == "") || ch.Mute {
			continue
		}
		a, b := x0, x1
		if ch.KeyLo > lowNote || (ch.KeyHi > 0 && ch.KeyHi < highNote) {
			a, b = xOf(max(ch.KeyLo, lowNote), false), xOf(min(ch.KeyHi, highNote), true)
		}
		col := trackCols[i]
		raw(c, func() {
			c.RRectHGrad(float64(a), float64(y), float64(b-a), float64(bh), 0.5, lerpColor(col, 0x000000, 0.15), lerpColor(col, 0xffffff, 0.12), 1)
		})
		y += bh
	}
}
