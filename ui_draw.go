package main

// Dessin de l'interface Layers Keys (design original : sombre, accents dorés).

import (
	"fmt"
	"math"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

// buildTag : version et date de la construction, affichées dans le plugin et les Paramètres
const buildTag = "v1.0.2"

const (
	colBg      = 0x070b13
	colHeader  = 0x0e1522
	colPanel   = 0x0f1623
	colRow     = 0x121a29
	colRowSel  = 0x1a2538
	colLine    = 0x23314a
	colText    = 0xeaeef6
	colText2   = 0x8d9ab2
	colGold    = 0xf2b705
	colGoldHi  = 0xffd23a
	colGoldDim = 0x8a6a08
	colRed     = 0xe03a3a
	colBlue    = 0x38a1ff
	colGreen   = 0x3ddc84
	colKeyW    = 0xfbf8ee
	colKeyB    = 0x0b0d11
	colDark    = 0x16110a
)

// couleur d'accent de chaque piste (comme sur la maquette)
// une couleur douce par piste (or, bleu, vert, corail, cyan, orange, violet, rose) : gardée telle quelle, quel que soit le thème
var trackCols = [nCh]uint32{0xe0b54a, 0x5b8fe6, 0x4fb889, 0xe07a6e, 0x4bb3c8, 0xe39456, 0x9a7ee0, 0xd779a6}

// acc / accHi : couleur d'accent en cours (couleur de la piste, sinon l'or du thème)
func (u *UI) acc() uint32 {
	if u.accCol != 0 {
		return u.accCol | rawCol
	}
	return colGold
}

func (u *UI) accHi() uint32 {
	if u.accCol != 0 {
		return lerpColor(u.accCol, 0xffffff, 0.2) | rawCol
	}
	return colGoldHi
}

// écriture lisible sur une couleur de piste
func onColor(col uint32) uint32 {
	r, g, b := float64(col>>16&255), float64(col>>8&255), float64(col&255)
	if 0.299*r+0.587*g+0.114*b > 150 {
		return colDark
	}
	return 0xffffff
}

// raw : dessine avec les vraies couleurs (sans le thème)
func raw(c *Canvas, f func()) {
	old := c.NoTheme
	c.NoTheme = true
	f()
	c.NoTheme = old
}

func clamp(v, lo, hi int) int {
	if v < lo {
		return lo
	}
	if v > hi {
		return hi
	}
	return v
}

func clamp01(v float64) float64 { return math.Max(0, math.Min(1, v)) }

func sgn(d int) float64 {
	if d > 0 {
		return 1
	}
	return -1
}

func (u *UI) reg(r region) {
	if r.row == 0 {
		r.row = u.regRow
	}
	u.regions = append(u.regions, r)
}

func (u *UI) hover(r rect) bool { return u.ov == nil && r.has(u.mx, u.my) }

func (u *UI) isActive(id string) bool { return u.active != nil && u.active.id == id }

// ---------------------------------------------------------------- éléments d'interface

func (u *UI) button(c *Canvas, id string, r rect, label string, on bool, font int, click func()) {
	if u.accCol != 0 { // dans le panneau Réglages, les Effets et l'EQ : la couleur de la piste
		u.buttonC(c, id, r, label, on, u.accCol, onColor(u.accCol), font, click)
		return
	}
	u.buttonC(c, id, r, label, on, colGold, colDark, font, click)
}

// bouton avec ses propres couleurs quand il est allumé
func (u *UI) buttonC(c *Canvas, id string, r rect, label string, on bool, onBg, onFg uint32, font int, click func()) {
	top, bot, fg := uint32(0x2b3850), uint32(0x172134), uint32(colText)
	edge := uint32(0x3a4c6b)
	if on {
		top, bot, fg = lerpColor(onBg, 0xffffff, 0.25), onBg, onFg
		edge = lerpColor(onBg, 0xffffff, 0.45)
	} else if u.hover(r) {
		top, bot = 0x384a68, 0x1f2c44
	}
	if u.isActive(id) {
		top, bot = lerpColor(top, 0x000000, 0.18), lerpColor(bot, 0x000000, 0.1)
	}
	x, y, w, h := float64(r.x), float64(r.y), float64(r.w), float64(r.h)
	tcol := on && isTrackCol(onBg)
	// le décor du bouton ne change qu'avec son état : on le garde en mémoire au lieu de le recalculer à chaque image
	k := hmix(hmix(hmix(uint64(top), uint64(bot)), uint64(edge)), uint64(r.w)<<20|uint64(r.h))
	if on {
		k = hmix(k, uint64(onBg)|1<<40)
	}
	if tcol {
		k = hmix(k, 7)
	}
	c.Memo("btn:"+id, k, r.x-9, r.y-9, r.w+18, r.h+19, func() {
		c.Glow(x, y+1, w, h, 7, 5, 0x000000, 0.35)
		deco := func() {
			if on {
				c.Glow(x, y, w, h, 7, 7, onBg, 0.22)
			}
			c.RRectGrad(x, y, w, h, 7, top, bot, 1)
			c.RRectStroke(x, y, w, h, 7, 1, edge, 0.55)
			c.Rect(r.x+5, r.y+1, r.w-10, 1, 0xffffff, 0.13)
		}
		if tcol {
			raw(c, deco)
		} else {
			deco()
		}
	})
	if tcol {
		raw(c, func() { c.Text(r.x, r.y, r.w, r.h, label, font, fg, 1) })
	} else {
		c.Text(r.x, r.y, r.w, r.h, label, font, fg, 1)
	}
	if click != nil {
		u.reg(region{r: r, id: id, down: func(x, y int) { click() }})
	}
}

func (u *UI) stepper(c *Canvas, id string, x, y, w, h int, text string, dec, inc func()) {
	c.RRectGrad(float64(x), float64(y), float64(w), float64(h), 7, 0x070b12, 0x0e1623, 1)
	c.RRectStroke(float64(x), float64(y), float64(w), float64(h), 7, 1, 0x26364f, 0.8)
	bw := 22
	l, rr := rect{x, y, bw, h}, rect{x + w - bw, y, bw, h}
	for k, b := range []rect{l, rr} {
		if u.hover(b) {
			c.RRect(float64(b.x), float64(b.y), float64(b.w), float64(b.h), 6, 0x39414d, 1)
		}
		s := "–"
		if k == 1 {
			s = "+"
		}
		c.Text(b.x, b.y, b.w, b.h, s, fontMdB, colText, 1)
	}
	vc := uint32(0xb4bfd2) // à zéro : chiffre neutre (gris bleuté de l'interface)
	if text != "+0" && text != "0" {
		vc = u.acc() // octave ou transposition changée : la couleur de la piste
	}
	c.Value(x+bw, y, w-2*bw, h, text, fontMdB, vc, 1)
	u.reg(region{r: l, id: id + "-", down: func(int, int) { dec() }})
	u.reg(region{r: rr, id: id + "+", down: func(int, int) { inc() }})
}

func isTrackCol(col uint32) bool {
	for _, t := range trackCols {
		if t == col {
			return true
		}
	}
	return false
}

// bouton rotatif : v de 0 à 1 ; bipolar = l'arc part du milieu
func (u *UI) knob(c *Canvas, id string, cx, cy, r float64, get func() float64, set func(float64), def float64, bipolar bool) {
	v := clamp01(get())
	a0, a1 := 0.75*math.Pi, 2.25*math.Pi
	hot := u.isActive(id) || u.hover(rect{int(cx - r - 3), int(cy - r - 3), int(2*r + 6), int(2*r + 6)})
	av := a0 + v*(a1-a0)
	lo, hi := a0, av
	if bipolar {
		m := a0 + 0.5*(a1-a0)
		lo, hi = math.Min(m, av), math.Max(m, av)
	}
	lit := hi-lo > 0.02
	acc, accHi := uint32(colGold), uint32(colGoldHi)
	if u.accCol != 0 {
		acc, accHi = u.accCol, lerpColor(u.accCol, 0xffffff, 0.2)
	}
	k := hf(hf(hf(hf(hf(1469598103934665603, cx), cy), r), lo), hi)
	k = hmix(hmix(k, uint64(acc)<<32|uint64(accHi)), uint64(b2i(hot)))
	m := int(r + 12)
	c.Memo(id, k, int(cx)-m, int(cy)-m, 2*m, 2*m+2, func() { u.knobPix(c, cx, cy, r, lo, hi, av, lit, hot, acc, accHi) })
	ir := rect{int(cx - r - 4), int(cy - r - 4), int(2*r + 8), int(2*r + 8)}
	u.reg(region{r: ir, id: id,
		down:  func(x, y int) { u.dragY, u.dragV = y, clamp01(get()) },
		drag:  func(x, y int) { set(clamp01(u.dragV + float64(u.dragY-y)/140)) },
		wheel: func(d int) { set(clamp01(get() + 0.03*sgn(d))) },
		dbl:   func() { set(def) }})
}

// knobPix : les pixels du bouton rotatif (gardés en mémoire par Memo)
func (u *UI) knobPix(c *Canvas, cx, cy, r, lo, hi, av float64, lit, hot bool, acc, accHi uint32) {
	a0, a1 := 0.75*math.Pi, 2.25*math.Pi
	c.GlowCircle(cx, cy+1, r+3, 6, 0x000000, 0.5)
	c.Circle(cx, cy, r+4, 0x05080d, 1)
	c.Arc(cx, cy, r+2, a0, a1, 3, 0x1e2a3f, 1)
	if lit {
		raw(c, func() {
			c.Arc(cx, cy, r+2, lo, hi, 7, acc, 0.16) // lueur
			c.Arc(cx, cy, r+2, lo, hi, 3, accHi, 1)
		})
	}
	// corps métal : anneau clair, puis face sombre avec reflet en haut à gauche
	rim := uint32(0x6b7a93)
	if hot {
		rim = 0x8a9ab6
	}
	c.Circle(cx, cy, r-1.5, rim, 1)
	c.Circle(cx, cy, r-2.5, 0x1a2233, 1)
	c.Circle(cx-r*0.12, cy-r*0.14, r-4.5, 0x2c3850, 1)
	c.Circle(cx+r*0.06, cy+r*0.08, r-6.5, 0x1b2436, 1)
	c.Circle(cx-r*0.28, cy-r*0.32, r*0.32, 0xffffff, 0.07)
	raw(c, func() {
		c.Line(cx+(r-13)*math.Cos(av), cy+(r-13)*math.Sin(av), cx+(r-5)*math.Cos(av), cy+(r-5)*math.Sin(av), 2.6, accHi, 1)
	})
}

// petit cadenas (HOLD verrouillé), centré sur cx, cy
func drawLock(c *Canvas, cx, cy float64, col uint32) {
	c.Arc(cx, cy-2, 2.8, math.Pi, 2*math.Pi, 1.5, col, 1)
	c.Line(cx-2.8, cy-2, cx-2.8, cy, 1.5, col, 1)
	c.Line(cx+2.8, cy-2, cx+2.8, cy, 1.5, col, 1)
	c.RRect(cx-4.5, cy-0.5, 9, 6.5, 1.5, col, 1)
}

// curseur horizontal (fader de console, doré)
func (u *UI) slider(c *Canvas, id string, x, y, w, h int, v float64, set func(float64), def float64) {
	u.sliderCol(c, id, x, y, w, h, v, set, def, colGold)
}

// sliderCol : fader de console dans une couleur donnée (couleur de la piste) :
// rainure fine graduée, trait lumineux, capuchon métal avec un repère de couleur
func (u *UI) sliderCol(c *Canvas, id string, x, y, w, h int, v float64, set func(float64), def float64, col uint32) {
	v = clamp01(v)
	fx, fw := float64(x), float64(w)
	ty := float64(y) + float64(h)/2
	hot := u.isActive(id) || u.hover(rect{x, y, w, h})
	sk := hmix(hf(uint64(w)<<20|uint64(h), v), uint64(col))
	if hot {
		sk = hmix(sk, 9)
	}
	// curseur dessiné une fois, puis recopié tant que sa valeur ne bouge pas
	c.Memo("sl:"+id, sk, x-12, y-12, w+24, h+24, func() {
		// graduations sous la rainure (tous les 10 %, plus longues au milieu)
		for k := 0; k <= 10; k++ {
			gx := fx + fw*float64(k)/10
			th := 2.0
			if k == 5 {
				th = 4
			}
			c.Line(gx, ty+5, gx, ty+5+th, 1, 0x56647d, 0.7)
		}
		// rainure
		c.RRect(fx, ty-2, fw, 4, 2, 0x02040a, 1)
		c.RRectStroke(fx, ty-2.5, fw, 5, 2.5, 1, 0x26364f, 0.6)
		tcol := isTrackCol(col)
		if v > 0.004 {
			lw := fw * v
			f := func() {
				c.Glow(fx, ty-1.5, lw, 3, 1.5, 5, col, 0.3)
				c.RRectHGrad(fx, ty-1.5, lw, 3, 1.5, lerpColor(col, 0x000000, 0.25), lerpColor(col, 0xffffff, 0.15), 1)
			}
			if tcol {
				raw(c, f)
			} else {
				f()
			}
		}
		// capuchon
		tx := fx + fw*v
		cw, chh := 11.0, 18.0
		if hot {
			cw, chh = 12, 19
		}
		c.Glow(tx-cw/2, ty-chh/2+1, cw, chh, 2.5, 5, 0x000000, 0.6)
		c.RRectGrad(tx-cw/2, ty-chh/2, cw, chh, 2.5, 0xf1f4f9, 0x8a95a8, 1)
		c.RRectStroke(tx-cw/2, ty-chh/2, cw, chh, 2.5, 1, 0x1a2230, 0.9)
		c.Rect(int(tx-cw/2)+2, int(ty-chh/2)+2, int(cw)-4, 1, 0xffffff, 0.7)
		if tcol {
			raw(c, func() { c.RRect(tx-1.5, ty-chh/2+3, 3, chh-6, 1.2, col, 1) })
		} else {
			c.RRect(tx-1.5, ty-chh/2+3, 3, chh-6, 1.2, col, 1)
		}
	})
	pos := func(px int) float64 { return clamp01(float64(px-x) / float64(w)) }
	u.reg(region{r: rect{x - 6, y, w + 12, h}, id: id,
		down:  func(px, py int) { set(pos(px)) },
		drag:  func(px, py int) { set(pos(px)) },
		wheel: func(d int) { set(clamp01(v + 0.03*sgn(d))) },
		dbl:   func() { set(def) }})
}

// ---------------------------------------------------------------- dessin général

func (u *UI) Draw(c *Canvas) {
	t0 := time.Now()
	defer func() { u.drawEnd = time.Now(); u.drawDur = u.drawEnd.Sub(t0) }()
	u.regions = u.regions[:0]
	if u.licShow {
		u.drawLicense(c)
		c.FlushText()
		return
	}
	defer c.endGlass()
	reuse := false
	if u.ov != nil && !u.ov.pop { // fenêtre en verre : l'écran du dessous est gardé quelques instants
		reuse = c.beginGlass(glassOwner{u.ov, u.bgGen, look.theme}, u.now())
	}
	if reuse { // fond recopié : le clavier reste en direct (les notes jouées s'allument tout de suite)
		c.glassLive(0, kbFrameTop-14, WinW, kbY+whiteH+20-kbFrameTop+14, func() { // le clavier, les molettes et PÉDALE
			u.drawKeyboard(c)
			u.drawSplitMarker(c)
			c.FlushText()
		})
	} else {
		c.VGrad(0, 0, c.W, c.H, 0x0a101b, 0x05080e)
		u.drawHeader(c)
		u.drawPresets(c)
		for i := 0; i < nCh; i++ {
			u.drawRow(c, i)
		}
		u.drawPanel(c)
		if u.ov != nil && !u.ov.pop {
			c.FlushText()
			c.glassSaveBg() // l'écran sans le clavier : le clavier sera redessiné en direct par-dessus
		}
		u.drawKeyboard(c)
		u.drawSplitMarker(c)
		u.drawFooter(c)
		u.drawToast(c)
		u.drawLearnMarks(c)
		c.FlushText() // première passe : le texte du fond
	}
	if u.welcome && u.ov == nil {
		u.drawWelcome(c)
		c.FlushText()
	}
	if u.ov != nil {
		u.drawOverlay(c)
		c.FlushText() // seconde passe : le texte de la fenêtre
	}
}

func (u *UI) drawHeader(c *Canvas) {
	c.Memo("header", 7, 0, 0, c.W, 60, func() { headerPix(c) }) // décor fixe du bandeau
	u.drawHeaderLive(c)
}

func headerPix(c *Canvas) {
	c.VGrad(0, 0, c.W, 58, 0x131d2f, 0x0a101b)
	c.Rect(0, 57, c.W, 1, colGoldDim, 0.55)
	c.Rect(0, 58, c.W, 1, 0x000000, 0.5)
	// reflets en diagonale, discrets
	for k := 0; k < 3; k++ {
		x := float64(240 + k*330)
		c.Tri(x, 0, x+120, 0, x+40, 57, 0xffffff, 0.018)
	}
	// logo : touches de piano dorées
	c.GlowCircle(36, 29, 12, 14, colGold, 0.35)
	c.RRectGrad(14, 12, 44, 34, 5, colGoldHi, colGoldDim, 1)
	for k := 0; k < 4; k++ {
		c.Rect(14+11*(k+1)-1, 26, 2, 20, 0x2a1f05, 0.8)
	}
	for _, k := range []int{0, 1, 3} {
		c.RRect(float64(14+11*(k+1)-5), 12, 10, 19, 2, 0x120d03, 1)
	}
}

func (u *UI) drawHeaderLive(c *Canvas) {
	c.Text(70, 8, 160, 30, "Layers Keys", fontXl, colGold, 0)
	pn := u.projectName()
	if u.changed {
		pn += " *"
	}
	if u.Plugin {
		c.Text(72, 36, 160, 14, "Plugin · "+buildTag, fontXs, colGold, 0) // version visible : on sait quel plugin le DAW a chargé
	} else {
		c.Text(72, 36, 150, 14, Tf("Projet : %s", pn), fontXs, colText2, 0)
	}
	if u.Plugin && u.PluginInfo != nil {
		notes, sound, refused := u.PluginInfo()
		nc := uint32(colRed)
		if notes > 0 {
			nc = colGreen
		}
		c.Circle(244, 22, 5, nc, 1)
		c.Text(254, 14, 136, 16, Tf("Notes reçues : %d", notes), fontXs, colText, 0)
		sc, st := uint32(colRed), T("Son : aucun")
		if sound {
			sc, st = colGreen, T("Son : OK")
		}
		if refused > 0 {
			sc, st = colRed, Tf("Son refusé par l'hôte (%d)", refused)
		}
		c.Circle(244, 42, 5, sc, 1)
		c.Text(254, 34, 136, 16, st, fontXs, colText, 0)
	}
	if u.Plugin { // ouvrir / enregistrer un fichier .lkeys : le même qu'en standalone
		u.button(c, "popen", rect{396, 14, 84, 30}, "Ouvrir…", false, fontSm, func() { u.OpenProjectMenu() })
		u.button(c, "psaveas", rect{486, 14, 98, 30}, "Enregistrer", false, fontSm, func() { u.pluginSaveMenu() })
	}
	if !u.Plugin {
		u.button(c, "pnew", rect{236, 14, 76, 30}, "Nouveau", false, fontSm, func() { u.NewProject() })
		u.button(c, "popen", rect{318, 14, 76, 30}, "Ouvrir", false, fontSm, func() { u.OpenProjectMenu() })
		u.button(c, "psave", rect{400, 14, 120, 30}, "Enregistrer", u.changed, fontSm, func() { u.SaveProject() })
	}

	if u.OnPiano != nil { // Android : bouton du piano tactile
		u.drawChordBox(c, rect{596, 6, 262, 46})
		u.buttonC(c, "touchpiano", rect{866, 14, 140, 30}, "PIANO TACTILE", false, colGold, colDark, fontSm, func() { u.OnPiano() })
	} else {
		u.drawChordBox(c, rect{596, 6, 400, 46})
	}

	col := uint32(colRed)
	if u.midiOK {
		col = colGreen
	}
	if !u.Plugin {
		c.GlowCircle(1018, 29, 5, 9, col, 0.6)
		c.Circle(1018, 29, 5, col, 1)
	}
	u.button(c, "settings", rect{1036, 14, 148, 30}, "Paramètres", false, fontMdB, func() { u.OpenSettings() })
}

// calcule l'accord des touches tenues (seulement quand les touches changent)
func (u *UI) updateChord() {
	var key [2]uint64
	var notes []int
	for n := 0; n < 128; n++ {
		if u.counts[n] > 0 {
			key[n/64] |= 1 << uint(n%64)
			notes = append(notes, n)
		}
	}
	u.chordLive = len(notes) > 0
	if key == u.chordKey {
		return
	}
	u.chordKey = key
	if len(notes) > 0 {
		u.chord = u.namer.Detect(notes)
		u.padFollow(u.chord, len(notes))
	} else {
		u.padFollow(ChordResult{Root: -1}, 0)
	}
}

func (u *UI) drawChordBox(c *Canvas, r rect) {
	u.updateChord()
	x, y, w, h := float64(r.x), float64(r.y), float64(r.w), float64(r.h)
	if u.chordLive {
		c.Glow(x, y, w, h, 12, 12, colGold, 0.28)
	}
	c.RRectGrad(x, y, w, h, 12, 0x03060a, 0x0b121d, 1)
	edge := uint32(0x2b3b57)
	if u.chordLive {
		edge = colGold
	}
	c.RRectStroke(x, y, w, h, 12, 1.5, edge, 1)
	c.Rect(r.x+14, r.y+2, r.w-28, 1, 0xffffff, 0.08)
	txt := u.chord.Name
	if txt == "" {
		txt = strings.Join(u.chord.Notes, "  ")
	}
	if txt == "" || !u.chordLive { // on ne joue pas : la barre est vide (aucune note ne reste affichée)
		c.Text(r.x, r.y, r.w, r.h, "JOUE UN ACCORD", fontSm, colText2, 1)
		return
	}
	col := uint32(colGoldHi)
	f := fontHg
	switch n := len([]rune(txt)); {
	case n > 26:
		f = fontMdB
	case n > 20:
		f = fontLg
	case n > 14:
		f = fontXl
	}
	ext := u.chordLive && r.w >= 380 && !u.cfg.NoIntervals // ligne du dessous : degrés de l'accord ou nom de l'intervalle
	var pills []degPill
	if ext {
		pills = u.chordPills()
	}
	if len(pills) == 0 {
		c.Text(r.x+8, r.y, r.w-16, r.h, txt, f, col, 1)
		return
	}
	if f == fontHg {
		f = fontXl
	}
	c.Text(r.x+8, r.y+1, r.w-16, 28, txt, f, col, 1)
	gap, tot := 4, -4
	for i := range pills {
		pills[i].w = textWidth(T(pills[i].s), fontXs) + 12
		tot += pills[i].w + gap
	}
	px := r.x + (r.w-tot)/2
	for _, p := range pills {
		c.RRect(float64(px), float64(r.y+30), float64(p.w), 13, 6.5, p.col, 0.2)
		c.RRectStroke(float64(px), float64(r.y+30), float64(p.w), 13, 6.5, 1, p.col, 0.7)
		c.Text(px, r.y+30, p.w, 13, p.s, fontXs, p.col|rawCol, 1)
		px += p.w + gap
	}
}

type degPill struct {
	s   string
	col uint32
	w   int
}

// intervalNames : nom de l'intervalle entre deux notes, de l'unisson à la double octave (traduit selon la langue :
// en anglais, à l'anglo-saxonne : MAJOR 3RD, DIMINISHED 5TH…)
var intervalNames = [25]string{"UNISSON", "SECONDE MINEURE", "SECONDE MAJEURE", "TIERCE MINEURE", "TIERCE MAJEURE", "QUARTE JUSTE",
	"QUINTE DIMINUÉE (TRITON)", "QUINTE JUSTE", "SIXTE MINEURE", "SIXTE MAJEURE", "SEPTIÈME MINEURE", "SEPTIÈME MAJEURE", "OCTAVE",
	"NEUVIÈME MINEURE", "NEUVIÈME MAJEURE", "DIXIÈME MINEURE", "DIXIÈME MAJEURE", "ONZIÈME JUSTE", "ONZIÈME AUGMENTÉE",
	"DOUZIÈME JUSTE", "TREIZIÈME MINEURE", "TREIZIÈME MAJEURE", "QUATORZIÈME MINEURE", "QUATORZIÈME MAJEURE", "DOUBLE OCTAVE"}

// intervalName : au-delà de deux octaves, on ramène l'écart dans la deuxième octave (une 17e se lit comme une 10e)
func intervalName(d int) string {
	for d > 24 {
		d -= 12
	}
	return intervalNames[d]
}

// chordPills : deux notes = le nom de l'intervalle ; un accord = ses degrés (1 3 5 b7 #9 …) dans l'ordre de l'empilement
func (u *UI) chordPills() []degPill {
	var notes []int
	var mask uint16
	for n := 0; n < 128; n++ {
		if u.counts[n] > 0 {
			notes = append(notes, n)
		}
	}
	if len(notes) < 2 {
		return nil
	}
	pcs := map[int]bool{}
	for _, n := range notes {
		pcs[n%12] = true
	}
	if len(pcs) == 2 || len(notes) == 2 {
		d := notes[len(notes)-1] - notes[0]
		return []degPill{{s: T(intervalName(d)), col: colGoldHi}}
	}
	root := u.chord.Root
	if root < 0 {
		return nil
	}
	for p := range pcs {
		mask |= 1 << uint((p-root+12)%12)
	}
	var out []degPill
	for _, i := range []int{0, 3, 4, 6, 7, 8, 9, 10, 11, 1, 2, 5} {
		if mask&(1<<uint(i)) == 0 {
			continue
		}
		s, col := degreeOf(i, mask)
		out = append(out, degPill{s: s, col: col})
	}
	// ordre musical : 1 3 5 7 puis les tensions 9 11 13
	rank := map[string]int{"1": 0, "b3": 1, "3": 1, "4": 1, "2": 1, "b5": 2, "5": 2, "#5": 2, "6": 3, "bb7": 3, "b7": 3, "7": 3,
		"b9": 4, "9": 5, "#9": 6, "11": 7, "#11": 8, "b13": 9, "13": 10}
	sort.SliceStable(out, func(a, b int) bool { return rank[out[a].s] < rank[out[b].s] })
	return out
}

func degreeOf(i int, mask uint16) (string, uint32) {
	has := func(k int) bool { return mask&(1<<uint(k)) != 0 }
	const (
		cRoot = colGoldHi
		cThd  = 0x6fa2f0
		cFif  = 0xaab4c6
		cSev  = 0x5cc898
		cExt  = 0xa98ef0
		cAlt  = 0xf0806e
	)
	sev := has(10) || has(11)
	switch i {
	case 0:
		return "1", cRoot
	case 1:
		return "b9", cAlt
	case 2:
		if !has(3) && !has(4) && !has(5) {
			return "2", cThd
		}
		return "9", cExt
	case 3:
		if has(4) {
			return "#9", cAlt
		}
		return "b3", cThd
	case 4:
		return "3", cThd
	case 5:
		if !has(3) && !has(4) {
			return "4", cThd
		}
		return "11", cExt
	case 6:
		if has(7) {
			return "#11", cAlt
		}
		return "b5", cAlt
	case 7:
		return "5", cFif
	case 8:
		// dominante altérée (3, b7 et b9 ou #9) : la sixte mineure se lit #5, comme dans le nom de l'accord
		if has(7) && !(has(4) && has(10) && !has(11) && (has(1) || has(3))) {
			return "b13", cAlt
		}
		return "#5", cAlt
	case 9:
		if has(3) && has(6) && !sev {
			return "bb7", cSev
		}
		if sev {
			return "13", cExt
		}
		return "6", cSev
	case 10:
		return "b7", cSev
	}
	return "7", cSev
}

func (u *UI) drawPresets(c *Canvas) {
	for i := 0; i < nPresets; i++ {
		i := i
		r := rect{16 + i*131, 68, 123, 44}
		on := u.cfg.Cur == i
		x, y, w, h := float64(r.x), float64(r.y), float64(r.w), float64(r.h)
		top, bot := uint32(0x1a2538), uint32(0x0f1625)
		if u.hover(r) {
			top, bot = 0x24324b, 0x15203a
		}
		named := presetNamed(i, u.cfg.Presets[i].Name)
		pk := hmix(uint64(top)<<24|uint64(bot), uint64(i))
		if on {
			pk = hmix(pk, 3)
		}
		if named {
			pk = hmix(pk, 5)
		}
		// décor de la fiche (ombre, cadre, coin replié, icône) : gardé en mémoire tant qu'il ne change pas
		c.Memo(fmt.Sprintf("preset%d", i), pk, r.x-12, r.y-12, r.w+24, r.h+25, func() {
			top, bot := top, bot
			if on {
				c.Glow(x, y, w, h, 9, 10, colGold, 0.3)
				// fond légèrement teinté par l'accent du thème
				top, bot = mixColor(c.tc(0x1a2538), c.tc(colGold), 0.2), mixColor(c.tc(0x0f1625), c.tc(colGold), 0.08)
			} else {
				c.Glow(x, y+1, w, h, 9, 5, 0x000000, 0.4)
			}
			if on {
				c.NoTheme = true
				c.RRectGrad(x, y, w, h, 9, top, bot, 1)
				c.NoTheme = false
			} else {
				c.RRectGrad(x, y, w, h, 9, top, bot, 1)
			}
			if on {
				c.RRectStroke(x, y, w, h, 9, 2, colGoldHi, 1)
			} else {
				c.RRectStroke(x, y, w, h, 9, 1, 0x2b3b57, 1)
			}
			ic := uint32(0x9fb2d3)
			if on {
				ic = colGoldHi
			}
			// coin replié : une « fiche »
			fold := uint32(0x2b3b57)
			if on {
				fold = colGoldHi
			}
			c.Tri(x+w-16, y+1.5, x+w-1.5, y+1.5, x+w-1.5, y+16, fold, 0.9)
			c.Tri(x+w-16, y+1.5, x+w-16, y+16, x+w-1.5, y+16, 0x05080e, 0.55)
			if named {
				c.Rect(r.x+24, r.y+10, 1, r.h-20, 0x2b3b57, 1)
			} else {
				drawIcon(c, icDownload, x+22, y+h/2, 20, ic, 1)
			}
		})
		numCol := uint32(colText2)
		if on {
			numCol = colGold
		}
		if name := u.cfg.Presets[i].Name; presetNamed(i, name) {
			// preset enregistré : son numéro à gauche, son nom en grand (sur 2 lignes s'il est long)
			c.Value(r.x+3, r.y, 20, r.h, fmt.Sprint(i+1), fontLg, numCol, 1)
			tw := r.w - 32 - 17 // à droite : le coin replié reste libre
			lines, f, lh := fitName(name, tw-2)
			ty := r.y + (r.h-len(lines)*lh)/2
			for k, l := range lines {
				c.TextRaw(r.x+32, ty+k*lh, tw, lh+1, l, f, colText, 0)
			}
		} else {
			c.Text(r.x+40, r.y+6, r.w-58, 12, fmt.Sprintf("PRESET %d", i+1), fontXs, numCol, 0)
			c.Text(r.x+40, r.y+20, r.w-46, 20, name, fontMdB, colText, 0)
		}
		u.reg(region{r: r, id: fmt.Sprintf("preset%d", i),
			down: func(x, y int) { u.applyPreset(i) },
			dbl:  func() { u.openRename(i) }})
	}
	u.drawStopAll(c, rect{1064, 68, 120, 44})
}

// bouton TOUT ARRÊTER : coupe tout le son d'un clic (notes bloquées, pédale, HOLD, pads) — comme Échap
func (u *UI) drawStopAll(c *Canvas, r rect) {
	x, y, w, h := float64(r.x), float64(r.y), float64(r.w), float64(r.h)
	hot := u.hover(r)
	top, bot := uint32(0x1a2538), uint32(0x0f1625)
	if hot {
		top, bot = 0x3a1c22, 0x24121a
	}
	if u.isActive("stopall") {
		top, bot = 0x5a1a22, 0x3a1018
	}
	c.Glow(x, y+1, w, h, 9, 5, 0x000000, 0.4)
	c.RRectGrad(x, y, w, h, 9, top, bot, 1)
	sc, sa := uint32(0x2b3b57), 1.0
	if hot {
		sc, sa = colRed, 0.8
	}
	c.RRectStroke(x, y, w, h, 9, 1, sc, sa)
	c.Text(r.x, r.y+7, r.w, 16, "TOUT ARRÊTER", fontMdB, colText, 1)
	c.Text(r.x, r.y+25, r.w, 12, "notes bloquées", fontXs, colText2, 1)
	u.reg(region{r: r, id: "stopall", down: func(int, int) {
		u.PanicAll()
		u.Toast(T("Tout le son est coupé"))
	}})
}

func (u *UI) applyPreset(i int) {
	u.cfg.Cur = i
	u.applySetup(u.cfg.Presets[i].Chans)
	u.markDirty()
}

// plugin : « Enregistrer » range le preset (gardé dans le projet du logiciel hôte) ou écrit un fichier .lkeys
func (u *UI) pluginSaveMenu() {
	items := []olItem{
		{text: Tf("Enregistrer le preset %d", u.cfg.Cur+1), sub: "gardé dans le projet du logiciel hôte", action: func() { u.savePreset() }},
		{text: "Enregistrer dans un fichier…", sub: "fichier .lkeys", action: func() { u.SaveProjectAs() }},
	}
	u.ov = &overlay{title: "Enregistrer", items: items, hint: "Clique sur un choix · Échap pour fermer"}
	u.ov.sel = u.ov.firstSelectable()
	u.host.Invalidate()
}

func (u *UI) savePreset() {
	i := u.cfg.Cur
	u.cfg.Presets[i].Chans = u.snapshot()
	u.markDirty()
	u.Toast(Tf("Preset %d « %s » enregistré", i+1, u.cfg.Presets[i].Name))
}

// niveau d'un vumètre, de 0 à 1
func meterLevel(p float64) float64 {
	if p < 0.0005 {
		return 0
	}
	return clamp01((20*math.Log10(p) + 54) / 54)
}

func dbText(v float64) string {
	if v <= -59.9 {
		return "-∞ dB"
	}
	return fmt.Sprintf("%+.1f dB", v)
}

func (u *UI) drawRow(c *Canvas, i int) {
	ch := u.eng.ch[i]
	u.regRow = i + 1 // tout ce qui est cliquable sur cette ligne appartient à la piste i
	defer func() { u.regRow = 0 }()
	u.accCol = trackCols[i] // pan, octave, transpo : à la couleur de la piste
	defer func() { u.accCol = 0 }()
	x, y := rowX, rowY0+i*(rowH+rowGap)
	r := rect{x, y, rowW, rowH}
	sel := u.isSel(i) // chaque piste sélectionnée s'allume à sa couleur
	fx, fy, fw, fh := float64(x), float64(y), float64(rowW), float64(rowH)
	top, bot := uint32(0x16203a), uint32(0x0d1424)
	if sel {
		top, bot = 0x1e2c4a, 0x111b30
	}
	rk := uint64(i + 1)
	if sel {
		rk |= 1 << 8
	}
	// fond de la piste (ombre, dégradé, cadre) : gardé en mémoire tant que la sélection ne change pas
	c.Memo(fmt.Sprintf("rowbg%d", i), rk, x-14, y-14, rowW+28, rowH+28, func() {
		if sel {
			raw(c, func() { c.Glow(fx, fy, fw, fh, 9, 11, trackCols[i], 0.22) })
		} else {
			c.Glow(fx, fy+1, fw, fh, 9, 6, 0x000000, 0.45)
		}
		c.RRectGrad(fx, fy, fw, fh, 9, top, bot, 1)
		if sel {
			raw(c, func() { c.RRectStroke(fx, fy, fw, fh, 9, 1.8, lerpColor(trackCols[i], 0xffffff, 0.15), 0.95) })
		} else {
			c.RRectStroke(fx, fy, fw, fh, 9, 1, 0x26364f, 0.9)
		}
		c.Rect(x+10, y+1, rowW-20, 1, 0xffffff, 0.06)
	})
	chSrc, _, _ := u.eng.ChInfo(i)
	empty := chSrc == nil && u.srcCfg[i].Kind == ""
	acc := trackCols[i]
	switch {
	case empty:
		acc = lerpColor(acc, 0x2a3446, 0.6)
	case ch.Mute:
		acc = lerpColor(acc, 0x2a3446, 0.55)
	}
	raw(c, func() {
		c.RRectGrad(float64(x+5), float64(y+6), 5, float64(rowH-12), 2.5, lerpColor(acc, 0xffffff, 0.3), acc, 1)
		if !empty && !ch.Mute {
			c.Glow(float64(x+5), float64(y+6), 5, float64(rowH-12), 2.5, 7, acc, 0.35)
		}
		c.Text(x+16, y, 24, rowH, fmt.Sprint(i+1), fontXl, acc, 1)
	})

	_, name, cat := u.eng.ChInfo(i)
	if empty {
		name, cat = "Piste vide", "Double-clique pour charger"
	}
	if u.labels[i] != "" {
		if empty {
			name, cat = u.labels[i], "Vide · double-clique pour charger"
		} else {
			cat = name + " · " + T(cat)
			name = u.labels[i]
		}
	}
	if u.labels[i] == "" && !empty {
		name = soundName(name)
	}
	txt := c.TextRaw // nom du son ou nom donné par le musicien : jamais traduit
	if empty && u.labels[i] == "" {
		txt = c.Text // « Piste vide »
	}
	showCat := empty // le nom seul, sans « SF2 · … » en dessous
	if u.isLoading(i) {
		cat, showCat = "CHARGEMENT…", true
	}
	tc, ic := uint32(colText), uint32(0xdbe6fb)
	if ch.Mute || empty {
		tc, ic = colText2, 0x5d6b85
	}
	drawIcon(c, u.rowIcon(i, empty), float64(x+62), float64(y+rowH/2), 26, ic, 1)
	nw := 160
	if z := chanZone(ch.KeyLo, ch.KeyHi); z != zoneAll { // split : petite étiquette bleue GAUCHE / DROITE
		nw = 104
		c.RRect(float64(x+194), float64(y+9), 52, 15, 7.5, colBlue, 0.9)
		c.Text(x+194, y+9, 52, 15, zoneLabel(z), fontXs, colDark, 1)
	}
	hold := len(u.eng.HoldChord(i)) > 0
	if showCat || hold {
		txt(x+86, y+7, nw, 20, name, fontMdB, tc, 0)
	} else {
		txt(x+86, y, nw, rowH, name, fontMdB, tc, 0)
	}
	if hc := u.eng.HoldChord(i); len(hc) > 0 { // HOLD verrouillé : cadenas + nom de l'accord gardé, à la place de la catégorie
		lbl := u.namer.Detect(hc).Name
		if lbl == "" {
			lbl = strings.Join(u.namer.Detect(hc).Notes, " ")
		}
		bw := mini(len([]rune(lbl))*7+30, 156)
		c.RRect(float64(x+86), float64(y+26), float64(bw), 17, 8.5, colBlue, 0.95)
		drawLock(c, float64(x+97), float64(y)+34.5, colDark)
		c.Text(x+105, y+26, bw-22, 17, lbl, fontSm, colDark, 0)
	} else if showCat {
		c.Text(x+86, y+27, 160, 14, cat, fontXs, colText2, 0)
	}

	u.reg(region{r: r, id: fmt.Sprintf("row%d", i),
		down: func(px, py int) { u.toggleTrack(i) }, // un clic allume la piste, un deuxième l'éteint
		dbl:  func() { u.addTrack(i); u.openSoundMenu(i) }})
	// la barre de couleur à gauche de la piste : un clic active / désactive la piste
	u.reg(region{r: rect{x, y, 16, rowH}, id: fmt.Sprintf("act%d", i),
		down: func(px, py int) {
			if u.selCount() <= 1 {
				u.selectOnly(i)
			}
			u.with(func() { ch.Mute = !ch.Mute })
			u.markDirty()
		}})
	u.reg(region{r: rect{x + 86, y + 4, 156, 20}, id: fmt.Sprintf("name%d", i),
		down: func(px, py int) { u.toggleTrack(i) },
		dbl:  func() { u.addTrack(i); u.openRenameTrack(i) }})

	// panoramique
	c.Text(x+246, y+3, 44, 12, "PAN", fontXs, colText2, 1)
	u.knob(c, fmt.Sprintf("pan%d", i), float64(x+268), float64(y+29), 10,
		func() float64 { return (ch.Pan + 1) / 2 },
		func(v float64) {
			u.with(func() { ch.Pan = math.Round((v*2-1)*20) / 20 })
			u.markDirty()
		}, 0.5, true)

	// octave et transposition
	c.Text(x+300, y+3, 76, 12, "OCTAVE", fontXs, colText2, 1)
	// bouton rotatif à crans (−3 … +3) : on tourne l'aiguille à la souris, double-clic = 0
	u.knob(c, fmt.Sprintf("oct%d", i), float64(x+320), float64(y+29), 10,
		func() float64 { return float64(ch.Oct+3) / 6 },
		func(v float64) {
			o := clamp(int(math.Round(v*6))-3, -3, 3)
			if o != ch.Oct {
				u.with(func() { ch.Oct = o })
				u.markDirty()
			}
		}, 0.5, true)
	oc := uint32(0xb4bfd2)
	if ch.Oct != 0 {
		oc = u.acc()
	}
	c.RRectGrad(float64(x+336), float64(y+18), 38, 22, 6, 0x070b12, 0x0e1623, 1)
	c.RRectStroke(float64(x+336), float64(y+18), 38, 22, 6, 1, 0x26364f, 0.8)
	c.Value(x+336, y+18, 38, 22, fmt.Sprintf("%+d", ch.Oct), fontMdB, oc, 1)
	c.Text(x+386, y+3, 76, 12, "TRANSPO", fontXs, colText2, 1)
	u.stepper(c, fmt.Sprintf("tr%d", i), x+386, y+17, 76, 24, fmt.Sprintf("%+d", ch.Trans),
		func() { u.with(func() { ch.Trans = clamp(ch.Trans-1, -12, 12) }); u.markDirty() },
		func() { u.with(func() { ch.Trans = clamp(ch.Trans+1, -12, 12) }); u.markDirty() })

	// muet, solo, maintien
	u.buttonC(c, fmt.Sprintf("mute%d", i), rect{x + 472, y + 17, 28, 24}, "M", ch.Mute, colRed, 0xffffff, fontMdB, func() {
		u.with(func() { ch.Mute = !ch.Mute })
		u.markDirty()
	})
	u.button(c, fmt.Sprintf("solo%d", i), rect{x + 508, y + 17, 28, 24}, "S", ch.Solo, fontMdB, func() {
		u.with(func() { ch.Solo = !ch.Solo })
		u.markDirty()
	})
	u.buttonC(c, fmt.Sprintf("hold%d", i), rect{x + 544, y + 17, 28, 24}, "H", ch.Hold, colBlue, colDark, fontMdB, func() {
		u.eng.SetHold(i, !ch.Hold)
		u.markDirty()
	})
	c.Text(x+470, y+3, 32, 12, "MUET", fontXs, colText2, 1)
	c.Text(x+506, y+3, 32, 12, "SOLO", fontXs, colText2, 1)
	c.Text(x+542, y+3, 32, 12, "HOLD", fontXs, colText2, 1)

	// volume et vumètre
	c.Text(x+582, y+3, 154, 12, "VOLUME", fontXs, colText2, 0)
	u.sliderCol(c, fmt.Sprintf("vol%d", i), x+582, y+14, 154, 18, volToPos(ch.Vol),
		func(v float64) {
			u.with(func() { ch.Vol = posToVol(v) })
			u.markDirty()
		}, 0.5, acc)
	c.RRectGrad(float64(x+582), float64(y+36), 154, 5, 2.5, 0x03060a, 0x0c1320, 1)
	if lv := meterLevel(ch.peak); lv > 0 {
		mc := uint32(colGreen)
		if lv > 0.93 {
			mc = colRed
		} else if lv > 0.8 {
			mc = colGoldHi
		}
		c.RRectHGrad(float64(x+582), float64(y+36), math.Max(5, 154*lv), 5, 2.5, lerpColor(mc, 0x000000, 0.45), mc, 1)
	}
	c.Value(x+736, y, 60, rowH, dbText(ch.Vol), fontSm, colText2, 2)
}

func (u *UI) drawPanel(c *Canvas) {
	ch := u.eng.ch[u.sel]
	px, py := panX, panY
	pc := trackCols[u.sel] // le panneau prend la couleur de la piste sélectionnée
	u.accCol = pc
	defer func() { u.accCol = 0 }()
	c.Glow(float64(px), float64(py+1), panW, panH, 12, 8, 0x000000, 0.45)
	c.RRectGrad(float64(px), float64(py), panW, panH, 12, 0x131d31, 0x0b121f, 1)
	c.RRectStroke(float64(px), float64(py), panW, panH, 12, 1, 0x2b3b57, 1)
	// grande icône du son, en filigrane doré (à la place de la photo)
	{
		chSrc0, _, _ := u.eng.ChInfo(u.sel)
		emp := chSrc0 == nil && u.srcCfg[u.sel].Kind == ""
		gx, gy := float64(px+panW-62), float64(py+32)
		raw(c, func() { drawIcon(c, u.rowIcon(u.sel, emp), gx, gy, 50, pc, 0.55) })
	}
	raw(c, func() {
		c.RRect(float64(px+1), float64(py+10), 3, 40, 1.5, pc, 1)
		c.Text(px+16, py+12, 200, 12, Tf("RÉGLAGES · SON %d", u.sel+1), fontXs, pc, 0)
	})
	chSrc, name, cat := u.eng.ChInfo(u.sel)
	if chSrc == nil && u.srcCfg[u.sel].Kind == "" {
		name, cat = "Vide", "AUCUN SON"
	}
	c.Text(px+16, py+26, panW-100, 22, u.trackTitle(u.sel), fontLg, colText, 0)
	if chSrc == nil && u.srcCfg[u.sel].Kind == "" {
		cat = "AUCUN SON · CLIQUE SUR « CHARGER UN SON »"
	} else if u.labels[u.sel] != "" {
		cat = name + " · " + T(cat)
	}
	if chSrc == nil && u.srcCfg[u.sel].Kind == "" { // un seul nom : la petite ligne n'apparaît que pour une piste vide
		c.Text(px+16, py+45, panW-100, 12, cat, fontXs, colText2, 0)
	}
	sel := u.sel
	bw := (panW - 32 - 8) / 2
	u.button(c, "changeSound", rect{px + 16, py + 58, bw, 30}, "CHARGER UN SON", false, fontSm, func() {
		u.openSoundMenu(sel)
	})
	u.button(c, "renameTrack", rect{px + 24 + bw, py + 58, bw, 30}, "RENOMMER", false, fontSm, func() {
		u.openRenameTrack(sel)
	})
	for k := 0; k < nParam; k++ {
		k := k
		col, row := k%4, k/4
		cx := float64(px + 16 + col*80 + 40)
		cy := float64(py + 122 + row*86)
		u.knob(c, fmt.Sprintf("p%d", k), cx, cy, 20,
			func() float64 { return ch.P[k] },
			func(v float64) {
				u.with(func() { ch.P[k] = v })
				u.markDirty()
			}, paramDefault[k], false)
		lw := 74 // étiquette espacée ; un mot long garde plus de place pour ne pas être coupé
		if len([]rune(T(paramNames[k]))) > 9 {
			lw = 86
		}
		c.Text(int(cx)-lw/2, int(cy)+27, lw, 12, paramNames[k], fontXs, colText2, 1)
		raw(c, func() { c.Value(int(cx)-40, int(cy)+40, 80, 14, paramText(k, ch.P[k]), fontSm, pc, 1) })
	}
	// une seule rangée : PÉDALE · FILTRE · EQ · EFFETS (Leslie, molette et aftertouch se règlent tout seuls selon le son)
	tw := (panW - 32 - 24) / 4
	ty := py + 280
	u.buttonC(c, "tgPedal", rect{px + 16, ty, tw, 28}, "PÉDALE", ch.Pedal, pc, onColor(pc), fontSm, func() {
		u.eng.SetPedalAware(sel, !ch.Pedal)
		u.markDirty()
	})
	u.buttonC(c, "tgFilter", rect{px + 24 + tw, ty, tw, 28}, "FILTRE", ch.Filter, pc, onColor(pc), fontSm, func() {
		u.with(func() { ch.Filter = !ch.Filter })
		u.markDirty()
	})
	fx := u.fxAt(u.sel)
	u.buttonC(c, "btnEQ", rect{px + 32 + 2*tw, ty, tw, 28}, "EQ", fx.EQ.On, pc, onColor(pc), fontSm, u.OpenEQ)
	fxLbl := "EFFETS"
	if n := u.fxActiveCount(); n > 0 {
		fxLbl = fmt.Sprintf("EFFETS·%d", n)
	}
	u.buttonC(c, "btnFX", rect{px + 40 + 3*tw, ty, tw, 28}, fxLbl, u.fxActiveCount() > 0, pc, onColor(pc), fontSm, u.OpenFXWin)
	// ce que font la molette et la pression sur cette piste (choisi tout seul selon la famille du son)
	ir := rect{px + 16, py + 316, panW - 32, 26}
	c.RRect(float64(ir.x), float64(ir.y), float64(ir.w), float64(ir.h), 7, 0x0a101a, 0.9)
	raw(c, func() { c.RRectStroke(float64(ir.x), float64(ir.y), float64(ir.w), float64(ir.h), 7, 1, pc, 0.35) })
	c.Text(ir.x, ir.y, ir.w, ir.h, u.autoInfo(sel), fontXs, pc|rawCol, 1)
	// split du clavier : zone de cette piste (TOUT / GAUCHE / DROITE) et note de coupure
	z := chanZone(ch.KeyLo, ch.KeyHi)
	u.buttonC(c, "zone", rect{px + 16, py + 350, bw, 26}, T("ZONE")+" : "+T(zoneLabel(z)), z != zoneAll, colBlue, colDark, fontSm, func() {
		u.cycleZone(sel)
	})
	spl := T("SPLIT") + " : " + u.noteName(u.splitNote())
	if u.splitLearning() {
		spl = T("JOUE LA NOTE…")
	}
	u.buttonC(c, "split", rect{px + 24 + bw, py + 350, bw, 26}, spl, u.splitLearning(), colBlue, colDark, fontSm, u.splitLearnStart)
	c.Rect(px+16, py+384, panW-32, 1, 0x2b3b57, 1)
	c.Text(px+16, py+390, 114, 18, "Volume général", fontMd, colText, 0)
	u.sliderCol(c, "master", px+130, py+390, 160, 18, u.eng.master,
		func(v float64) { u.eng.SetMaster(v); u.markDirty() }, 0.8, pc)
	c.Value(px+292, py+390, 44, 18, fmt.Sprintf("%d%%", int(math.Round(u.eng.master*100))), fontSm, pc|rawCol, 2)
	c.Text(px+16, py+408, 114, 18, "Réverbération", fontMd, colText, 0)
	u.sliderCol(c, "reverb", px+130, py+408, 160, 18, u.eng.revAmt,
		func(v float64) { u.eng.SetReverb(v); u.markDirty() }, 0.15, pc)
	c.Value(px+292, py+408, 44, 18, fmt.Sprintf("%d%%", int(math.Round(u.eng.revAmt*100))), fontSm, pc|rawCol, 2)
}

func (u *UI) drawKeyboard(c *Canvas) {
	n := len(u.whites)
	fx, fy, fw, fh := float64(kbX-8), float64(kbFrameTop), float64(n*whiteW+16), float64(kbY+whiteH+6-kbFrameTop)
	// les touches ne changent que quand une note est jouée ou lâchée : le dessin est gardé en mémoire
	k := hmix(1469598103934665603, uint64(look.on)<<16|uint64(look.white)<<8|uint64(look.black))
	k = hmix(k, uint64(n))
	var bits [2]uint64
	for i := 0; i < 128; i++ { // counts est une table : on parcourt toutes les notes (pas len(counts))
		if u.counts[i] > 0 {
			bits[i/64] |= 1 << (i % 64)
		}
	}
	k = hmix(hmix(k, bits[0]), bits[1])
	k = hmix(k, uint64(u.eng.octave+8))
	k = hmix(k, u.keysMotion())
	c.Memo("keyboard", k, int(fx)-12, int(fy)-12, int(fw)+24, int(fh)+26, func() { u.keysPix(c, fx, fy, fw, fh) })
	wc := curWhite()
	for _, w := range u.whites {
		if w%12 == 0 && !u.lit(w) && u.cfg.KeyNames == 0 {
			c.Text(u.whiteX[w]-6, kbY+whiteH-14, whiteW+11, 12, u.noteName(w), fontXs, wc.label, 1)
		}
	}
	u.drawLitNames(c)
	u.drawZoneLine(c)
	u.keysInput(c, n)
}

// keysPix : les pixels du clavier (cadre et touches), sans texte
func (u *UI) keysPix(c *Canvas, fx, fy, fw, fh float64) {
	c.Glow(fx, fy+2, fw, fh, 10, 10, 0x000000, 0.5)
	c.RRectGrad(fx, fy, fw, fh, 10, colGoldHi, colGoldDim, 1) // liseré doré
	c.RRectGrad(fx+1.5, fy+1.5, fw-3, fh-3, 9, 0x131a27, 0x05070b, 1)
	oc := curOnCol() // couleur des touches jouées (Personnalisation)
	now := u.now()
	// touches crème, plates et fines (dessin de la maquette 1.0.2)
	c.NoTheme = true
	for _, w := range u.whites {
		x := u.whiteX[w]
		top, bot := uint32(0xf4efe3), uint32(0xd9d1bf)
		if !u.inZone(w) { // hors de la zone jouée par le clavier MIDI : touche grisée
			top, bot = 0xbdb7aa, 0xa49e92
		}
		on := u.lit(w)
		if on {
			top, bot = lerpColor(oc.base, 0xffffff, 0.35), oc.base
		}
		d, _ := u.keyDepth(w, now)
		lip := int(math.Round(6 * (1 - d))) // tranche avant (épaisseur de la touche) : cachée quand la touche est au fond
		c.VGrad(x, kbY, whiteW-1, whiteH-lip, lerpColor(top, 0x6e675c, 0.28*d), lerpColor(bot, 0x6e675c, 0.12*d))
		if lip > 0 {
			c.VGrad(x, kbY+whiteH-lip, whiteW-1, lip, lerpColor(bot, 0x4a443a, 0.35), lerpColor(bot, 0x2a2620, 0.7))
		}
		if d > 0 { // la touche descend sous le cadre et entre ses voisines : ombres en haut et sur les côtés
			c.VGrad(x, kbY, whiteW-1, int(3+10*d), lerpColor(top, 0x1a1712, 0.6*d), lerpColor(top, 0x6e675c, 0.28*d))
			c.Rect(x, kbY, 1, whiteH-lip, 0x000000, 0.35*d)
			c.Rect(x+whiteW-2, kbY, 1, whiteH-lip, 0x000000, 0.35*d)
		}
		if !on {
			c.Rect(x, kbY, 1, whiteH-lip, 0xffffff, 0.5*(1-d))
		}
		// reflet laqué sur l'avant de la touche : il glisse et s'éteint quand la touche bascule vers le bas
		if !on {
			gy := kbY + whiteH - lip - 44 + int(12*d)
			gb := lerpColor(top, bot, float64(gy-kbY)/float64(whiteH))
			c.VGrad(x+1, gy, whiteW-3, 44-int(12*d), gb, lerpColor(bot, 0xffffff, 0.6*(1-d)))
		}
	}
	for _, b := range u.blacks {
		top, bot := uint32(0x2a2f38), uint32(0x07090c)
		on := u.lit(b.note)
		if on {
			top, bot = lerpColor(oc.base, 0xffffff, 0.2), lerpColor(oc.base, 0x000000, 0.3)
		}
		d, _ := u.keyDepth(b.note, now)
		cap := int(math.Round(7 * (1 - d)))                      // biseau avant, plus clair : il disparaît quand la touche s'enfonce
		c.Rect(b.r.x-1, b.r.y, b.r.w+2, b.r.h+1, 0x000000, 0.35) // ombre portée sur les blanches
		c.VGrad(b.r.x, b.r.y, b.r.w, b.r.h-cap, top, bot)
		if cap > 0 {
			c.VGrad(b.r.x, b.r.y+b.r.h-cap, b.r.w, cap, lerpColor(bot, 0x5a6070, 0.6), lerpColor(bot, 0x5a6070, 0.25))
		}
		if !on {
			c.Rect(b.r.x+2, b.r.y, 2, b.r.h-cap-4, 0xffffff, 0.14*(1-0.6*d))
		}
		// reflet laqué : une lueur près de l'avant, qui recule et s'éteint quand la touche s'enfonce
		if !on {
			ry := b.r.y + b.r.h - cap - 26 + int(8*d)
			c.VGrad(b.r.x+2, ry, b.r.w-4, 26-int(8*d), lerpColor(top, bot, 0.6), lerpColor(top, 0x9aa6ba, 0.38*(1-0.8*d)))
		}
	}
	c.NoTheme = false
}

// keysInput : clic sur les touches, molettes et aide sous le clavier
func (u *UI) keysInput(c *Canvas, n int) {
	if n >= 0 {
		u.keysRegion(n)
	}
	u.keysFooter(c)
}

func (u *UI) keysRegion(n int) {
	u.reg(region{r: rect{kbX, kbY, n * whiteW, whiteH}, id: "keys",
		down: func(x, y int) {
			if k := u.mouseKey(x, y); k >= 0 {
				u.mouseNote = k
				u.press(1, k, mouseVel(y))
			}
		},
		drag: func(x, y int) {
			k := u.mouseKey(x, y)
			if k != u.mouseNote {
				if u.mouseNote >= 0 {
					u.release(1, u.mouseNote)
				}
				u.mouseNote = k
				if k >= 0 {
					u.press(1, k, mouseVel(y))
				}
			}
		},
		up: func(x, y int) {
			if u.mouseNote >= 0 {
				u.release(1, u.mouseNote)
				u.mouseNote = -1
			}
		}})
}

func (u *UI) keysFooter(c *Canvas) {
	u.drawWheels(c)
	hint := "Espace = sustain  ·  Échap = tout arrêter"
	c.Text(kbX-8, kbY+whiteH+6, 250, 14, hint, fontXs, colText2, 0)
	if featExtras { // lecteur audio et pads continus : retirés de cette version
		u.drawPlayer(c, 410, kbY+whiteH+9)
		u.drawPadButton(c, 812, kbY+whiteH+9)
	}
	pc, pt := uint32(0x2a3039), uint32(colText2)
	if u.eng.sustain {
		pc, pt = colGold, colDark
	}
	c.RRect(1090, float64(kbY+whiteH+4), 94, 16, 8, pc, 1)
	c.Text(1090, kbY+whiteH+4, 94, 16, "PÉDALE", fontXs, pt, 1)
}

// ---------------------------------------------------------------- lecteur audio

func fmtTime(t float64) string {
	n := int(t)
	return fmt.Sprintf("%d:%02d", n/60, n%60)
}

func (u *UI) drawPlayer(c *Canvas, x, y int) {
	pl := u.eng.Player
	name := "Lecteur audio…"
	if pl.Loaded() {
		name = pl.Name
	}
	u.button(c, "plOpen", rect{x, y, 90, 18}, name, false, fontXs, func() {
		p, ok := u.host.OpenFile("audio")
		if !ok {
			return
		}
		go func() {
			if err := pl.Load(p); err != nil {
				u.Toast(filepath.Base(p) + " : " + fileErrText(err))
			} else {
				u.markDirty()
			}
		}()
	})
	if !pl.Loaded() {
		return
	}
	on := pl.Playing()
	lbl := "▶"
	if on {
		lbl = "II"
	}
	u.button(c, "plPlay", rect{x + 94, y, 28, 18}, lbl, on, fontSm, func() {
		if pl.Playing() {
			pl.Pause()
		} else {
			pl.Play()
		}
		u.markDirty()
	})
	u.button(c, "plStop", rect{x + 126, y, 28, 18}, "■", false, fontSm, func() { pl.Stop(); u.markDirty() })
	cur, tot := pl.Times()
	frac := 0.0
	if tot > 0 {
		frac = cur / tot
	}
	u.slider(c, "plPos", x+168, y, 80, 18, frac, func(v float64) { pl.Seek(v) }, 0)
	c.Text(x+262, y+2, 76, 14, fmtTime(cur)+" / "+fmtTime(tot), fontXs, colText2, 0)
	u.slider(c, "plVol", x+346, y, 44, 18, pl.Vol(), func(v float64) { pl.SetVol(v) }, 0.8)
}

// ---------------------------------------------------------------- molettes (pitch bend et modulation)

func (u *UI) wheel(c *Canvas, id string, r rect, v float64, lit bool, setFromY func(y int), release func()) {
	x, y, w, h := float64(r.x), float64(r.y), float64(r.w), float64(r.h)
	c.Glow(x, y+2, w, h, 8, 8, 0x000000, 0.5)
	c.RRectGrad(x-3, y-3, w+6, h+6, 9, 0x2b3850, 0x0a0f18, 1) // logement
	c.RRectGrad(x, y, w, h, 7, 0x070b12, 0x0e1523, 1)
	// la molette : des stries qui défilent avec la valeur
	off := math.Mod(v*h*1.7, 9)
	for yy := -9 + off; yy < h; yy += 9 {
		ly := y + yy
		if ly < y+3 || ly > y+h-4 {
			continue
		}
		shade := 0.5 + 0.5*math.Cos((ly-y)/h*math.Pi) // plus clair au centre : effet de rondeur
		c.Rect(r.x+3, int(ly), r.w-6, 2, lerpColor(0x3a465c, 0xc2cce0, shade*0.75), 1)
		c.Rect(r.x+3, int(ly)+2, r.w-6, 1, 0x000000, 0.45)
	}
	c.RRectGrad(x, y, w, h*0.22, 7, 0x000000, 0x000000, 0) // (réservé)
	c.Rect(r.x+1, r.y, r.w-2, int(h*0.18), 0x000000, 0.35)
	c.Rect(r.x+1, r.y+int(h*0.82), r.w-2, int(h*0.18), 0x000000, 0.35)
	// repère doré
	my := y + h*(1-v)
	col := uint32(colGoldHi)
	if lit {
		c.Glow(x, my-2, w, 4, 2, 9, colGold, 0.5)
	}
	c.RRect(x-2, my-2, w+4, 4, 2, col, 1)
	u.reg(region{r: rect{r.x - 4, r.y - 4, r.w + 8, r.h + 8}, id: id,
		down: func(px, py int) { setFromY(py) },
		drag: func(px, py int) { setFromY(py) },
		up: func(px, py int) {
			if release != nil {
				release()
			}
		},
		wheel: func(d int) { setFromY(int(my) - int(6*sgn(d))) }})
}

func (u *UI) drawWheels(c *Canvas) {
	pr := rect{10, kbFrameTop + 12, 18, kbY + whiteH - kbFrameTop - 12}
	mr := rect{48, kbFrameTop + 12, 18, kbY + whiteH - kbFrameTop - 12}
	h := float64(pr.h)
	fromY := func(r rect, y int) float64 { return clamp01(1 - (float64(y)-float64(r.y))/h) }
	bend := float64(u.eng.Bend())
	pv := 0.5 + bend/16384
	u.wheel(c, "wheelPitch", pr, pv, math.Abs(bend) > 200, func(y int) {
		v := fromY(pr, y)
		if math.Abs(v-0.5) < 0.04 { // zone morte au centre
			v = 0.5
		}
		u.eng.SetBend(int(math.Round((v - 0.5) * 2 * 8191)))
	}, func() { u.eng.SetBend(0) })
	mv := u.eng.ModWheel()
	u.wheel(c, "wheelMod", mr, mv, mv > 0.02, func(y int) { u.eng.SetMod(fromY(mr, y)) }, nil)
	lw := max(pr.w+16, 34)
	c.Text(pr.x+pr.w/2-lw/2, kbY+whiteH+8, lw, 12, "PITCH", fontXs, colText2, 1)
	c.Text(mr.x+mr.w/2-lw/2, kbY+whiteH+8, lw, 12, "MOD", fontXs, colText2, 1)
}

func (u *UI) drawFooter(c *Canvas) {
	c.Rect(0, 706, c.W, 1, 0x1c2840, 1)
	c.VGrad(0, 707, c.W, 37, 0x0a101b, 0x05080e)
	mx := c.W / 2
	c.RRectHGrad(float64(mx-250), 718, 120, 2, 1, 0x05080e, colGold, 1)
	c.RRectHGrad(float64(mx+130), 718, 120, 2, 1, colGold, 0x05080e, 1)
	c.Text(0, 708, c.W, 20, "By JB Praise", fontLg, colGold, 1)
	c.Text(0, 727, c.W, 14, "for church musician", fontXs, colText2, 1)
	if u.licSt.State == LicDemo {
		r := rect{16, 712, 230, 26}
		u.buttonC(c, "licpill", r, "Démo : "+FormatDemoLeft(u.licSt.DemoLeft)+" — Activer", false, colGold, colDark, fontSm, func() { u.licShow = true })
	}
}

func (u *UI) drawToast(c *Canvas) {
	u.mu.Lock()
	msg := u.toast
	u.mu.Unlock()
	if msg == "" {
		return
	}
	w := len([]rune(msg))*7 + 48
	if w > 1000 {
		w = 1000
	}
	if w < 200 {
		w = 200
	}
	x := (c.W - w) / 2
	c.RRect(float64(x), 654, float64(w), 34, 8, 0x2a1a18, 0.97)
	c.RRectStroke(float64(x), 654, float64(w), 34, 8, 1.5, colRed, 1)
	c.Text(x+12, 654, w-24, 34, msg, fontMd, colText, 1)
}

// ---------------------------------------------------------------- fenêtres de choix

func (u *UI) drawOverlay(c *Canvas) {
	o := u.ov
	if o.pop {
		u.drawPopup(c, o)
		return
	}
	if o.settings {
		u.drawSettingsWin(c)
		return
	}
	w, h := 640, 540
	if o.input {
		h = 170
	}
	x, y := (c.W-w)/2, 80
	if o.wide {
		w, h = 1120, 600
		x, y = (c.W-w)/2, 60
	}
	if o.input {
		y = 200
	}
	u.reg(region{r: rect{0, 0, c.W, c.H}, id: "ovbg", down: func(int, int) { u.closeOverlay() }})
	u.reg(region{r: rect{x, y, w, h}, id: "ovpanel", down: func(int, int) {}})
	glassPanel(c, x, y, w, h, 12, 0.5)
	c.Text(x+20, y+14, w-40, 24, o.title, fontLg, colGold, 0)
	u.closeX(c, rect{x + w - 44, y + 12, 28, 28}, "ovclose")
	if o.back != nil && !o.input {
		back := o.back
		u.buttonC(c, "ovback", rect{x + w - 152, y + 11, 96, 30}, T("◀ Retour"), false, colGold, colDark, fontSm, back)
	}
	if o.custom != nil && o.trackCol {
		u.accCol = trackCols[clamp(u.fxTr, 0, nCh-1)]
		defer func() { u.accCol = 0 }()
	}
	if o.custom != nil {
		o.custom(c, rect{x + 20, y + 52, w - 40, h - 90})
		c.Text(x+20, y+h-30, w-40, 16, o.hint, fontXs, colText2, 0)
		return
	}
	if o.input {
		c.RRect(float64(x+20), float64(y+56), float64(w-40), 36, 6, 0x0c0e11, 1)
		c.RRectStroke(float64(x+20), float64(y+56), float64(w-40), 36, 6, 1.5, colGold, 1)
		c.Text(x+30, y+56, w-60, 36, o.text+"|", fontMdB, colText, 0)
		c.Text(x+20, y+h-34, w-40, 16, o.hint, fontXs, colText2, 0)
		return
	}
	top := y + 48
	if o.filterable {
		c.RRect(float64(x+20), float64(y+46), float64(w-40), 30, 6, 0x0c0e11, 1)
		ft, fc := "Filtre : tape le nom d'un son…", uint32(colText2)
		if o.filter != "" {
			ft, fc = o.filter+"|", colText
		}
		c.Text(x+30, y+46, w-60, 30, ft, fontMd, fc, 0)
		top = y + 86
	}
	vis := o.visible()
	rowh := 28
	if o.sel >= 0 && o.follow { // la liste suit la sélection seulement après les flèches du clavier
		o.clampScroll(vis)
		o.follow = false
	}
	if len(vis) == 0 {
		c.Text(x+20, top+10, w-40, 20, "Aucun son ne correspond.", fontMd, colText2, 0)
	}
	for k := 0; k < ovRows; k++ {
		idx := o.scroll + k
		if idx >= len(vis) {
			break
		}
		ii := vis[idx]
		it := o.items[ii]
		r := rect{x + 14, top + k*rowh, w - 52, rowh - 2}
		if it.header {
			c.Text(r.x+6, r.y+6, r.w, 16, strings.ToUpper(it.text), fontXs, colGold, 0)
			continue
		}
		if ii == o.sel {
			c.RRect(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 6, 0x39414d, 1)
			c.RRectStroke(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 6, 1.5, colGoldDim, 1)
		} else if r.has(u.mx, u.my) {
			c.RRect(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 6, 0x2a3039, 1)
		}
		subW := 190
		if it.sub == "" {
			subW = 0
		} else if sw := textWidth(T(it.sub), fontXs) + 4; sw > subW { // le petit texte de droite s'élargit s'il le faut
			subW = mini(sw, r.w-textWidth(T(it.text), fontMd)-40)
		}
		c.Text(r.x+10, r.y, r.w-subW-24, r.h, it.text, fontMd, colText, 0)
		if it.sub != "" {
			c.Text(r.x+r.w-subW-8, r.y, subW, r.h, it.sub, fontXs, colText2, 2)
		}
		ii2 := ii
		u.reg(region{r: r, id: fmt.Sprintf("ov%d", ii2), down: func(int, int) { u.overlayChoose(ii2) }})
	}
	if len(vis) > ovRows {
		th := ovRows * rowh
		hot := rect{x + w - 38, top, 34, th}.has(u.mx, u.my) || (u.active != nil && u.active.id == "ovscroll")
		bw, col := 10.0, uint32(colGoldDim)
		if hot {
			bw, col = 18, colGold // sous la souris : la barre grossit
		}
		bx := float64(x+w-21) - bw/2
		c.RRect(bx, float64(top), bw, float64(th), bw/2, 0x0c0e11, 1)
		bh := math.Max(40, float64(th)*float64(ovRows)/float64(len(vis)))
		by := float64(top) + (float64(th)-bh)*float64(o.scroll)/float64(len(vis)-ovRows)
		c.RRect(bx, by, bw, bh, bw/2, col, 1)
	}
	maxS := len(vis) - ovRows
	if maxS < 0 {
		maxS = 0
	}
	wheel := func(d int) {
		o.scroll = clamp(o.scroll-3*int(sgn(d)), 0, maxS)
	}
	u.reg(region{r: rect{x, top, w, ovRows * rowh}, id: "ovwheel", wheel: wheel})
	if maxS > 0 {
		// barre de défilement : on l'attrape et on la fait glisser, ou on clique dessus pour sauter
		th := ovRows * rowh
		bh := int(math.Max(40, float64(th)*float64(ovRows)/float64(len(vis))))
		grab := 0
		place := func(py int) {
			f := float64(py-top-grab) / float64(th-bh)
			o.scroll = clamp(int(math.Round(f*float64(maxS))), 0, maxS)
			u.host.Invalidate()
		}
		u.reg(region{r: rect{x + w - 38, top, 34, th}, id: "ovscroll", wheel: wheel,
			down: func(px, py int) {
				by := top + (th-bh)*o.scroll/maxS
				if py >= by && py < by+bh {
					grab = py - by // on garde la barre sous la souris
				} else {
					grab = bh / 2
				}
				place(py)
			},
			drag: func(px, py int) { place(py) }})
	}
	c.Text(x+20, y+h-30, w-40, 16, o.hint, fontXs, colText2, 0)
}

// icône d'une piste : vide = note, sinon celle reconnue d'après le son
func (u *UI) rowIcon(i int, empty bool) int {
	if empty {
		return icNote
	}
	return u.trackIcon(i)
}

// presetNamed : le preset porte un nom donné par le musicien (pas « Preset 3 »)
func presetNamed(i int, name string) bool {
	return name != "" && name != fmt.Sprintf("Preset %d", i+1) && name != Tf("Preset %d", i+1)
}

// fitName : le nom d'un preset tient toujours en entier dans son cadre. On garde la plus grande
// écriture possible : 1 ligne en grand, sinon 2 lignes en grand, puis une taille en dessous
// (jusqu'à 3 lignes). Un mot trop long pour une ligne est coupé avec un trait d'union, en dernier.
func fitName(s string, w int) ([]string, int, int) {
	fonts := []struct{ f, lh, max int }{{fontLg, 18, 2}, {fontMdB, 15, 2}, {fontSm, 13, 3}, {fontXs, 12, 3}}
	for k := range fonts { // écritures agrandies : lignes plus hautes, donc parfois une ligne de moins
		fonts[k].lh = int(float64(fonts[k].lh)*textScale() + 0.5)
		fonts[k].max = min(fonts[k].max, max(1, 44/fonts[k].lh))
	}
	for _, cut := range []bool{false, true} {
		for _, ft := range fonts {
			if ls, ok := wrapName(s, ft.f, w, ft.max, cut); ok {
				return ls, ft.f, ft.lh
			}
		}
	}
	lh := fonts[len(fonts)-1].lh
	n := max(1, 44/lh)
	ls, _ := wrapName(s, fontXs, w, n, true)
	if len(ls) > n {
		ls = ls[:n]
	}
	return ls, fontXs, lh
}

// wrapName : range les mots en lignes de largeur w (2 lignes : coupure la plus équilibrée)
func wrapName(s string, font, w, maxL int, cut bool) ([]string, bool) {
	if textWidth(s, font) <= w {
		return []string{s}, true
	}
	if l1, l2, ok := splitName(s, font, w); ok {
		return []string{l1, l2}, true
	}
	var lines []string
	cur := ""
	for _, wd := range strings.Fields(s) {
		if cur != "" && textWidth(cur+" "+wd, font) <= w {
			cur += " " + wd
			continue
		}
		if cur != "" {
			lines = append(lines, cur)
			cur = ""
		}
		for textWidth(wd, font) > w { // mot trop long pour une ligne
			if !cut {
				return nil, false
			}
			rs := []rune(wd)
			n := len(rs) - 1
			for n > 1 && textWidth(string(rs[:n])+"-", font) > w {
				n--
			}
			lines = append(lines, string(rs[:n])+"-")
			wd = string(rs[n:])
		}
		cur = wd
	}
	if cur != "" {
		lines = append(lines, cur)
	}
	return lines, len(lines) <= maxL
}

// splitName : coupe le nom en 2 lignes, au mot qui équilibre le mieux les deux lignes ;
// ok seulement si les deux lignes tiennent dans la largeur
func splitName(s string, font, w int) (string, string, bool) {
	words := strings.Fields(s)
	if len(words) < 2 {
		return s, "", false
	}
	best, bd := 1, 1<<30
	for k := 1; k < len(words); k++ {
		a, b := textWidth(strings.Join(words[:k], " "), font), textWidth(strings.Join(words[k:], " "), font)
		if d := max(a, b); d < bd {
			best, bd = k, d
		}
	}
	return strings.Join(words[:best], " "), strings.Join(words[best:], " "), bd <= w
}

// closeX : la croix de fermeture en haut à droite d'une fenêtre
func (u *UI) closeX(c *Canvas, cr rect, id string) {
	bg, fg := uint32(0x1a2538), uint32(colText2)
	if u.hover(cr) {
		bg, fg = 0x5a2630, 0xffffff
	}
	c.RRect(float64(cr.x), float64(cr.y), float64(cr.w), float64(cr.h), 8, bg, 0.9)
	m := float64(cr.w) / 3
	c.Line(float64(cr.x)+m, float64(cr.y)+m, float64(cr.x+cr.w)-m, float64(cr.y+cr.h)-m, 1.8, fg, 1)
	c.Line(float64(cr.x+cr.w)-m, float64(cr.y)+m, float64(cr.x)+m, float64(cr.y+cr.h)-m, 1.8, fg, 1)
	u.reg(region{r: cr, id: id, down: func(int, int) { u.closeOverlay() }})
}
