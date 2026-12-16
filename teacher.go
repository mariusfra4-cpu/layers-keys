package main

import "fmt"

// Mode professeur : un clavier fin de 88 touches (La0 à Do8) pour montrer un accord à un élève.
// Les touches tenues prennent la couleur de leur degré (fondamentale, tierce, quinte, septième, tensions)
// et affichent le nom de la note et le degré. ◀ ▶ décalent la zone jouée par le clavier MIDI.
const (
	tLo, tHi = 21, 108
	tWW      = 21 // largeur d'une touche blanche
	tWH      = 92
	tBW, tBH = 14, 58
)

func isBlackPC(pc int) bool { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10 }

func (u *UI) drawTeacher(c *Canvas) {
	fx, fy, fw, fh := 80.0, float64(kbY-8), float64(WinW-92), float64(whiteH+14) // presque toute la largeur : molettes fines à gauche
	c.Glow(fx, fy+2, fw, fh, 10, 10, 0x000000, 0.5)
	c.RRectGrad(fx, fy, fw, fh, 10, colGoldHi, colGoldDim, 1)
	c.RRectGrad(fx+1.5, fy+1.5, fw-3, fh-3, 9, 0x131a27, 0x05070b, 1)

	// barre du haut
	bx, by := 94, kbY-2
	c.RRect(float64(bx), float64(by), 132, 20, 10, colGold, 1)
	c.Text(bx, by, 132, 20, T("MODE PROFESSEUR"), fontXs, colDark, 1)
	lo := lowNote + 12*u.teachOct
	hi := highNote + 12*u.teachOct
	u.button(c, "teachL", rect{bx + 142, by, 26, 20}, "◀", false, fontSm, func() {
		if lowNote+12*(u.teachOct-1) >= tLo {
			u.teachOct--
		}
	})
	c.RRectGrad(float64(bx+172), float64(by), 150, 20, 6, 0x070b12, 0x0e1623, 1)
	c.Text(bx+172, by, 150, 20, fmt.Sprintf("%s  –  %s", u.noteName(lo), u.noteName(hi)), fontSm, colText, 1)
	u.button(c, "teachR", rect{bx + 326, by, 26, 20}, "▶", false, fontSm, func() {
		if highNote+12*(u.teachOct+1) <= tHi {
			u.teachOct++
		}
	})
	u.button(c, "teachFix", rect{bx + 362, by, 70, 20}, T("FIGER"), u.teachFix, fontXs, func() { u.teachFix = !u.teachFix })

	// à droite : l'accord et ses degrés, en clair pour l'élève
	pills := u.chordPills()
	legend := []struct {
		s   string
		col uint32
	}{{"FOND.", colGoldHi}, {"TIERCE", 0x6fa2f0}, {"QUINTE", 0xaab4c6}, {"7e / 6te", 0x5cc898}, {"9 · 11 · 13", 0xa98ef0}, {"ALTÉRÉE", 0xf0806e}}
	lx := bx + 446
	for _, l := range legend {
		w := textWidth(T(l.s), fontXs) + 18
		c.Circle(float64(lx+5), float64(by+10), 4, l.col, 1)
		c.Text(lx+12, by, w-12, 20, T(l.s), fontXs, colText2, 0)
		lx += w + 6
	}
	_ = pills

	// les 88 touches
	ky := kbY + 26
	var mask uint16
	root := u.chord.Root
	if root >= 0 {
		for n := 0; n < 128; n++ {
			if u.counts[n] > 0 {
				mask |= 1 << uint((n%12-root+12)%12)
			}
		}
	}
	whites := 0
	for n := tLo; n <= tHi; n++ {
		if !isBlackPC(n % 12) {
			whites++
		}
	}
	x0 := int(fx) + (int(fw)-whites*tWW)/2
	wx := map[int]int{}
	x := x0
	for n := tLo; n <= tHi; n++ {
		if !isBlackPC(n % 12) {
			wx[n] = x
			x += tWW
		}
	}
	// zone jouée par le clavier MIDI : un trait doré au-dessus
	if a, ok := wx[lo]; ok {
		b := wx[hi] + tWW
		c.RRect(float64(a), float64(ky-5), float64(b-a-1), 3, 1.5, colGold, 0.9)
	}
	degCol := func(n int) (string, uint32, bool) {
		if u.counts[n] <= 0 {
			return "", 0, false
		}
		if root < 0 {
			return "", colGold, true
		}
		s, col := degreeOf((n%12-root+12)%12, mask)
		return s, col, true
	}
	c.NoTheme = true
	for n := tLo; n <= tHi; n++ {
		if isBlackPC(n % 12) {
			continue
		}
		x := wx[n]
		top, bot := uint32(0xf4efe3), uint32(0xd9d1bf)
		if n < lo || n > hi {
			top, bot = 0xbdb7aa, 0xa49e92
		}
		_, col, on := degCol(n)
		if on {
			top, bot = lerpColor(col, 0xffffff, 0.35), col
		}
		c.VGrad(x, ky, tWW-1, tWH, top, bot)
		if !on {
			c.Rect(x, ky, 1, tWH, 0xffffff, 0.5)
		}
	}
	for n := tLo; n <= tHi; n++ {
		if !isBlackPC(n % 12) {
			continue
		}
		bx := wx[n-1] + tWW - tBW/2 - 1
		top, bot := uint32(0x2a2f38), uint32(0x07090c)
		_, col, on := degCol(n)
		if on {
			top, bot = lerpColor(col, 0xffffff, 0.2), lerpColor(col, 0x000000, 0.3)
		}
		c.VGrad(bx, ky, tBW, tBH, top, bot)
		if !on {
			c.Rect(bx+2, ky, 2, tBH-10, 0xffffff, 0.14)
		}
	}
	c.NoTheme = false
	// noms des Do, puis notes tenues : nom de la note et degré
	for n := tLo; n <= tHi; n++ {
		if n%12 == 0 && u.counts[n] <= 0 {
			c.Text(wx[n]-6, ky+tWH-14, tWW+11, 12, u.noteName(n), fontXs, 0x7a7466|rawCol, 1)
		}
	}
	for n := tLo; n <= tHi; n++ {
		deg, col, on := degCol(n)
		if !on {
			continue
		}
		var kx, kw, ty int
		if isBlackPC(n % 12) {
			kx, kw, ty = wx[n-1]+tWW-tBW/2-1, tBW, ky+tBH+4
		} else {
			kx, kw, ty = wx[n], tWW-1, ky+tWH-30
		}
		name := u.namer.nm(n%12, false)
		if deg != "" {
			w := textWidth(deg, fontXs) + 8
			if w < 16 {
				w = 16
			}
			cx := kx + kw/2 - w/2
			c.RRect(float64(cx), float64(ty-16), float64(w), 14, 7, 0x0a0f18, 0.9)
			c.RRectStroke(float64(cx), float64(ty-16), float64(w), 14, 7, 1, col, 1)
			c.Text(cx, ty-16, w, 14, deg, fontXs, col|rawCol, 1)
		}
		c.Text(kx-6, ty, kw+12, 14, name, fontXs, 0x10141c|rawCol, 1)
	}
	u.reg(region{r: rect{x0, ky, whites * tWW, tWH}, id: "keys",
		down: func(px, py int) {
			if k := teachKeyAt(wx, px, py-ky); k >= 0 {
				u.mouseNote = k
				u.press(1, k, 100)
			}
		},
		up: func(int, int) {
			if u.mouseNote >= 0 {
				u.release(1, u.mouseNote)
				u.mouseNote = -1
			}
		}})
}

func teachKeyAt(wx map[int]int, x, y int) int {
	if y < tBH {
		for n := tLo; n <= tHi; n++ {
			if isBlackPC(n % 12) {
				bx := wx[n-1] + tWW - tBW/2 - 1
				if x >= bx && x < bx+tBW {
					return n
				}
			}
		}
	}
	for n, wxx := range wx {
		if x >= wxx && x < wxx+tWW {
			return n
		}
	}
	return -1
}
