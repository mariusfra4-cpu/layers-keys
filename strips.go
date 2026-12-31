package main

// Pistes en tranches verticales (JB Layer) : comme une console de mixage.
// Chaque tranche : numéro + icône de l'instrument + famille, nom du son sur deux lignes,
// panoramique, octave, transposition, muet / solo / maintien, fader de volume vertical et vumètre.
// Les réglages restent ceux de chaque piste : rien ne passe d'une piste à l'autre.

import (
	"fmt"
	"math"
	"strings"
)

const (
	stripW, stripGap = 102, 4
	stripH           = panH
	stripHeadH       = 56
)

func stripX(i int) int { return rowX + i*(stripW+stripGap) }

// stripName : le nom du son tient toujours en entier dans la tranche (2 lignes au plus) :
// on garde la plus grande écriture possible, puis on descend d'une taille, et en dernier on coupe le mot.
func stripName(s string, w int) ([]string, int, int) {
	fonts := []struct{ f, lh int }{{fontSm, 13}, {fontXs, 12}}
	for _, cut := range []bool{false, true} {
		for _, ft := range fonts {
			lh := int(float64(ft.lh)*textScale() + 0.5)
			if ls, ok := wrapName(s, ft.f, w, 2, cut); ok {
				return ls, ft.f, lh
			}
		}
	}
	ls, _ := wrapName(s, fontXs, w, 2, true)
	if len(ls) > 2 {
		ls = ls[:2]
		r := []rune(ls[1])
		for len(r) > 1 && textWidth(string(r)+"…", fontXs) > w {
			r = r[:len(r)-1]
		}
		ls[1] = string(r) + "…"
	}
	return ls, fontXs, int(12*textScale() + 0.5)
}

// familyLabel : la famille du son, en petites capitales (PIANO, STRINGS, CLOCHES…)
func (u *UI) familyLabel(i int, empty bool) string {
	if empty {
		return T("VIDE")
	}
	if k := u.trackFamily(i); k >= 0 && k < nCat {
		n := T(catNames[k])
		if r := []rune(n); len(r) > 10 { // « CUIVRES & VENTS » : le premier mot suffit
			n = strings.Fields(n)[0]
		}
		return n
	}
	return ""
}

func (u *UI) drawStrip(c *Canvas, i int) {
	ch := u.eng.ch[i]
	u.regRow = i + 1
	defer func() { u.regRow = 0 }()
	u.accCol = trackCols[i]
	defer func() { u.accCol = 0 }()
	x, y := stripX(i), rowY0
	w, h := stripW, stripH
	fx, fy, fw, fh := float64(x), float64(y), float64(w), float64(h)
	sel := u.isSel(i)
	chSrc, _, _ := u.eng.ChInfo(i)
	empty := chSrc == nil && u.srcCfg[i].Kind == ""
	col := trackCols[i]
	acc := col
	switch {
	case empty:
		acc = lerpColor(col, 0x2a3446, 0.6)
	case ch.Mute:
		acc = lerpColor(col, 0x2a3446, 0.55)
	}

	// fond de la tranche : gardé en mémoire tant que la sélection ne change pas
	rk := uint64(i+1) | uint64(b2i(sel))<<8 | uint64(b2i(empty))<<9 | uint64(b2i(ch.Mute))<<10
	c.Memo(fmt.Sprintf("strbg%d", i), rk, x-12, y-12, w+24, h+24, func() {
		if sel {
			raw(c, func() { c.Glow(fx, fy, fw, fh, 8, 10, col, 0.22) })
		} else {
			c.Glow(fx, fy+1, fw, fh, 8, 6, 0x000000, 0.45)
		}
		top, bot := uint32(0x16203a), uint32(0x0b1120)
		if sel {
			top, bot = 0x1d2a45, 0x0f1729
		}
		c.RRectGrad(fx, fy, fw, fh, 8, top, bot, 1)
		// reflet en diagonale (verre)
		c.Tri(fx+fw*0.15, fy, fx+fw*0.55, fy, fx, fy+fh*0.45, 0xffffff, 0.025)
		if sel {
			raw(c, func() { c.RRectStroke(fx, fy, fw, fh, 8, 1.6, lerpColor(col, 0xffffff, 0.15), 0.95) })
		} else {
			c.RRectStroke(fx, fy, fw, fh, 8, 1, 0x26364f, 0.9)
		}
		raw(c, func() { c.RRect(fx+1, fy+1, fw-2, 3, 1.5, acc, 1) }) // bande de couleur en haut
		c.Rect(x+6, y+stripHeadH, w-12, 1, 0x26364f, 0.8)
	})

	// en-tête : numéro + icône collés, famille à droite, nom du son en dessous
	raw(c, func() { c.Text(x+6, y+7, 14, 16, fmt.Sprint(i+1), fontMdB, acc, 0) })
	ic := uint32(0xdbe6fb)
	if ch.Mute || empty {
		ic = 0x5d6b85
	}
	nx := x + 6 + textWidth(fmt.Sprint(i+1), fontMdB) + 4
	drawIcon(c, u.rowIcon(i, empty), float64(nx+8), float64(y+15), 15, ic, 1)
	c.Text(nx+20, y+8, x+w-6-(nx+20), 14, u.familyLabel(i, empty), fontXs, colText2, 2)

	_, name, _ := u.eng.ChInfo(i)
	txt := c.TextRaw
	tc := uint32(colText)
	switch {
	case u.labels[i] != "":
		name = u.labels[i]
	case empty:
		name, txt, tc = "Double-clic pour charger", c.Text, colText2
	default:
		name = soundName(name)
	}
	if ch.Mute {
		tc = colText2
	}
	if u.isLoading(i) {
		name, txt = "CHARGEMENT…", c.Text
	}
	if txt != nil && (empty && u.labels[i] == "" || u.isLoading(i)) {
		name, txt = T(name), c.TextRaw // traduit une fois, puis mesuré et affiché tel quel
	}
	ls, f, lh := stripName(name, w-12)
	if empty && u.labels[i] == "" { // piste vide : petit texte gris, comme une indication
		ls, _ = wrapName(name, fontXs, w-12, 2, true)
		f, lh = fontXs, int(12*textScale()+0.5)
	}
	ny := y + 26
	if len(ls) == 1 {
		ny += lh / 2
	}
	for k, l := range ls {
		txt(x+6, ny+k*lh, w-12, lh, l, f, tc, 0)
	}
	if hc := u.eng.HoldChord(i); len(hc) > 0 { // HOLD verrouillé : cadenas + accord gardé
		lbl := u.namer.Detect(hc).Name
		if lbl == "" {
			lbl = strings.Join(u.namer.Detect(hc).Notes, " ")
		}
		c.RRect(fx+4, fy+stripHeadH-15, fw-8, 13, 6.5, colBlue, 0.95)
		drawLock(c, fx+12, fy+stripHeadH-8.5, colDark)
		c.Text(x+18, y+stripHeadH-15, w-24, 13, lbl, fontXs, colDark, 0)
	}

	hr := rect{x, y, w, stripHeadH}
	u.reg(region{r: rect{x, y, w, h}, id: fmt.Sprintf("row%d", i),
		down: func(px, py int) { u.toggleTrack(i) },
		dbl:  func() { u.addTrack(i); u.openSoundMenu(i) }})
	u.reg(region{r: hr, id: fmt.Sprintf("name%d", i),
		down: func(px, py int) { u.toggleTrack(i) },
		dbl:  func() { u.addTrack(i); u.openRenameTrack(i) }})
	// la bande de couleur en haut : un clic active / désactive la piste
	u.reg(region{r: rect{x, y, w, 6}, id: fmt.Sprintf("act%d", i),
		down: func(px, py int) {
			if u.selCount() <= 1 {
				u.selectOnly(i)
			}
			u.with(func() { ch.Mute = !ch.Mute })
			u.markDirty()
		}})

	cx := x + w/2
	// panoramique
	c.Text(x, y+59, w, 12, "PAN", fontXs, colText2, 1)
	u.knob(c, fmt.Sprintf("pan%d", i), float64(cx), float64(y+87), 10,
		func() float64 { return (ch.Pan + 1) / 2 },
		func(v float64) {
			u.with(func() { ch.Pan = math.Round((v*2-1)*20) / 20 })
			u.markDirty()
		}, 0.5, true)
	// octave et transposition
	sw := 62
	c.Text(x, y+106, w, 12, "OCTAVE", fontXs, colText2, 1)
	u.stepper(c, fmt.Sprintf("oct%d", i), cx-sw/2, y+120, sw, 18, fmt.Sprintf("%+d", ch.Oct),
		func() { u.with(func() { ch.Oct = clamp(ch.Oct-1, -3, 3) }); u.markDirty() },
		func() { u.with(func() { ch.Oct = clamp(ch.Oct+1, -3, 3) }); u.markDirty() })
	c.Text(x, y+141, w, 12, "TRANSPO", fontXs, colText2, 1)
	u.stepper(c, fmt.Sprintf("tr%d", i), cx-sw/2, y+155, sw, 18, fmt.Sprintf("%+d", ch.Trans),
		func() { u.with(func() { ch.Trans = clamp(ch.Trans-1, -12, 12) }); u.markDirty() },
		func() { u.with(func() { ch.Trans = clamp(ch.Trans+1, -12, 12) }); u.markDirty() })
	// muet, solo, maintien
	bw := 22
	bx := cx - (3*bw+8)/2
	u.buttonC(c, fmt.Sprintf("mute%d", i), rect{bx, y + 177, bw, 17}, "M", ch.Mute, colRed, 0xffffff, fontSm, func() {
		u.with(func() { ch.Mute = !ch.Mute })
		u.markDirty()
	})
	u.buttonC(c, fmt.Sprintf("solo%d", i), rect{bx + bw + 4, y + 177, bw, 17}, "S", ch.Solo, jbBlue, 0xffffff, fontSm, func() {
		u.with(func() { ch.Solo = !ch.Solo })
		u.markDirty()
	})
	u.buttonC(c, fmt.Sprintf("hold%d", i), rect{bx + 2*(bw+4), y + 177, bw, 17}, "H", ch.Hold, colBlue, colDark, fontSm, func() {
		u.eng.SetHold(i, !ch.Hold)
		u.markDirty()
	})
	// volume : fader vertical, graduations à gauche (avec de l'espace), vumètre à droite
	c.Text(x, y+197, w, 12, "VOLUME", fontXs, colText2, 1)
	fy0, fy1 := y+222, y+387
	u.vfader(c, fmt.Sprintf("vol%d", i), x, fy0, w, fy1-fy0, faderPos(ch.Vol),
		func(v float64) {
			u.with(func() { ch.Vol = faderVol(v) })
			u.markDirty()
		}, faderPos(0), acc, ch.peak)
	c.RRectGrad(float64(cx-25), float64(y+398), 50, 17, 4, 0x070b12, 0x0e1623, 1)
	c.RRectStroke(float64(cx-25), float64(y+398), 50, 17, 4, 1, 0x2e3d56, 0.9)
	c.Value(cx-25, y+398, 50, 17, dbText(ch.Vol), fontXs, colText, 1)
}

// échelle du fader vertical : graduations régulières (+6, 0, -6, -12, -24, -∞), comme sur une console
var faderMarks = []struct {
	db, p float64
	s     string
}{{-60, 0, "-∞"}, {-24, 0.2, "-24"}, {-12, 0.4, "-12"}, {-6, 0.6, "-6"}, {0, 0.8, "0"}, {6, 1, "+6"}}

// faderPos : position (0…1) du fader pour un volume en dB
func faderPos(db float64) float64 {
	m := faderMarks
	if db <= m[0].db {
		return 0
	}
	for k := 1; k < len(m); k++ {
		if db <= m[k].db {
			return m[k-1].p + (m[k].p-m[k-1].p)*(db-m[k-1].db)/(m[k].db-m[k-1].db)
		}
	}
	return 1
}

// faderVol : volume en dB pour une position du fader (en bas : silence)
func faderVol(p float64) float64 {
	m := faderMarks
	p = clamp01(p)
	if p < 0.005 {
		return -60
	}
	for k := 1; k < len(m); k++ {
		if p <= m[k].p {
			db := m[k-1].db + (m[k].db-m[k-1].db)*(p-m[k-1].p)/(m[k].p-m[k-1].p)
			return math.Round(db*2) / 2
		}
	}
	return m[len(m)-1].db
}

// vfader : fader vertical de console. Graduations régulières à gauche, rainure remplie à la couleur
// de la piste, capuchon métal avec un trait de couleur, vumètre stéréo à droite.
func (u *UI) vfader(c *Canvas, id string, x, y, w, h int, v float64, set func(float64), def float64, col uint32, peak float64) {
	v = clamp01(v)
	cx := float64(x + 54)
	fy, fh := float64(y), float64(h)
	hot := u.isActive(id) || u.hover(rect{x, y, w, h})
	pos := func(p float64) float64 { return fy + fh*(1-p) }
	sk := hmix(hf(uint64(w)<<20|uint64(h), v), uint64(col))
	if hot {
		sk = hmix(sk, 9)
	}
	c.Memo("vf:"+id, sk, x+30, y-16, 40, h+32, func() {
		for k := 0; k <= 25; k++ { // petits traits tous les 1/25, plus longs aux graduations
			ty := fy + fh*float64(k)/25
			if k%5 == 0 {
				c.Line(cx-17, ty, cx-10, ty, 1, 0x5a687f, 0.9)
			} else {
				c.Line(cx-15, ty, cx-11, ty, 1, 0x3a465c, 0.7)
			}
		}
		// rainure
		c.RRect(cx-2.5, fy-4, 5, fh+8, 2.5, 0x02040a, 1)
		c.RRectStroke(cx-3, fy-4.5, 6, fh+9, 3, 1, 0x26364f, 0.6)
		ty := pos(v)
		if v > 0.004 {
			raw(c, func() {
				c.Glow(cx-1.5, ty, 3, fy+fh-ty, 1.5, 5, col, 0.35)
				c.RRectGrad(cx-1.5, ty, 3, fy+fh-ty, 1.5, lerpColor(col, 0xffffff, 0.2), lerpColor(col, 0x000000, 0.35), 1)
			})
		}
		// capuchon métal vertical, avec un trait à la couleur de la piste au milieu
		cw, chh := 20.0, 28.0
		if hot {
			cw, chh = 21, 29
		}
		c.Glow(cx-cw/2, ty-chh/2+2, cw, chh, 3, 6, 0x000000, 0.65)
		c.RRectGrad(cx-cw/2, ty-chh/2, cw, chh, 3, 0xf4f6fa, 0x8d97a8, 1)
		c.RRectStroke(cx-cw/2, ty-chh/2, cw, chh, 3, 1, 0x1a2230, 0.9)
		c.Rect(int(cx-cw/2)+2, int(ty-chh/2)+2, int(cw)-4, 1, 0xffffff, 0.8)
		c.Rect(int(cx-cw/2)+2, int(ty), int(cw)-4, 1, 0x5a6476, 0.6)
		raw(c, func() { c.RRect(cx-cw/2+3, ty+1.5, cw-6, 2, 1, col, 1) })
	})
	// chiffres des graduations (le texte est dessiné à chaque image, hors mémoire)
	for _, m := range faderMarks {
		c.Text(x+4, int(pos(m.p))-6, int(cx)-19-x-4, 12, m.s, fontXs, 0x6c788f, 2)
	}
	// vumètre stéréo (en direct, hors mémoire)
	mx := cx + 15
	for k := 0; k < 2; k++ {
		c.RRect(mx+float64(k*10), fy-4, 4, fh+8, 2, 0x03060a, 1)
	}
	if lv := meterLevel(peak); lv > 0 {
		for k, l := range []float64{lv, lv * 0.94} {
			mh := (fh + 8) * l
			raw(c, func() {
				c.RRectGrad(mx+float64(k*10), fy+fh+4-mh, 4, mh, 2, lerpColor(0x2fd06a, 0xff4a3a, l), 0x2fd06a, 1)
			})
		}
	}
	u.reg(region{r: rect{x + 30, y - 16, 40, h + 32}, id: id,
		down:  func(px, py int) { u.dragY, u.dragV = py, v },
		drag:  func(px, py int) { set(clamp01(u.dragV + float64(u.dragY-py)/float64(h))) },
		wheel: func(d int) { set(clamp01(v + 0.03*sgn(d))) },
		dbl:   func() { set(def) }})
}
