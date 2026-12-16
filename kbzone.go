package main

// Clavier de l'écran (88 touches) et zone jouée par le clavier MIDI (Do1 à Do6 par défaut).
// ◀ ▶ décalent toute la zone d'une octave : le clavier MIDI joue plus grave ou plus aigu.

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

func (u *UI) setKbOct(o int) {
	o = clamp(o, -((zoneLo - lowNote) / 12), (highNote-zoneHi)/12)
	if o == u.eng.octave {
		return
	}
	u.PanicAll() // aucune note ne reste bloquée pendant le décalage
	u.with(func() { u.eng.octave = o })
	u.markDirty()
}

// barre en haut du cadre : ◀ zone ▶ et trait doré au-dessus des touches jouées par le clavier MIDI
func (u *UI) drawZoneBar(c *Canvas) {
	s := u.kbShift()
	by := kbFrameTop + 6
	bx := kbX + 6
	o := u.eng.octave
	u.button(c, "kbL", rect{bx, by, 26, 20}, "◀", false, fontSm, func() { u.setKbOct(o - 1) })
	c.RRectGrad(float64(bx+30), float64(by), 150, 20, 6, 0x070b12, 0x0e1623, 1)
	tc := uint32(colText)
	if o != 0 {
		tc = colGoldHi
		c.RRectStroke(float64(bx+30), float64(by), 150, 20, 6, 1.2, colGold, 0.9)
	}
	c.Text(bx+30, by, 150, 20, u.noteName(zoneLo+s)+"  –  "+u.noteName(zoneHi+s), fontSm, tc, 1)
	u.button(c, "kbR", rect{bx + 184, by, 26, 20}, "▶", false, fontSm, func() { u.setKbOct(o + 1) })
	if a, ok := u.whiteX[zoneLo+s]; ok {
		b := u.whiteX[zoneHi+s] + whiteW
		c.RRect(float64(a), float64(kbY-6), float64(b-a-1), 3, 1.5, colGold, 0.9)
	}
}

// drawLitNames : le nom de chaque note jouée, sur sa touche
func (u *UI) drawLitNames(c *Canvas) {
	for n := lowNote; n <= highNote; n++ {
		if !u.lit(n) {
			continue
		}
		name := u.namer.nm(n%12, false)
		if x, ok := u.whiteX[n]; ok {
			c.Text(x-6, kbY+whiteH-30, whiteW+11, 14, name, fontXs, 0x10141c|rawCol, 1)
			continue
		}
		for _, b := range u.blacks {
			if b.note == n {
				c.Text(b.r.x-6, b.r.y+b.r.h+4, b.r.w+12, 14, name, fontXs, 0x10141c|rawCol, 1)
			}
		}
	}
}
