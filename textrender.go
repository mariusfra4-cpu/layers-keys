//go:build !windows

package main

// Texte dessiné par le programme lui-même (polices intégrées) : utilisé sur Mac (et pour les aperçus de test).
// Sous Windows, c'est GDI qui dessine le texte ; ici on obtient le même rendu sur toutes les machines.

import (
	_ "embed"
	"image"
	"sync"

	"golang.org/x/image/font"
	"golang.org/x/image/font/opentype"
	"golang.org/x/image/font/sfnt"
	"golang.org/x/image/math/fixed"
)

//go:embed fonts/DejaVuSans.ttf
var fontSymbolData []byte

//go:embed fonts/DejaVuSans-Bold.ttf
var fontSansBoldData []byte

//go:embed fonts/DejaVuSerif.ttf
var fontSerifData []byte

//go:embed fonts/DejaVuSerif-Bold.ttf
var fontSerifBoldData []byte

//go:embed fonts/DejaVuSansMono.ttf
var fontMonoData []byte

//go:embed fonts/DejaVuSansMono-Bold.ttf
var fontMonoBoldData []byte

type glyphImg struct {
	ok      bool
	dx, dy  int // position du coin haut-gauche par rapport au point d'écriture
	w, h    int
	alpha   []uint8
	advance fixed.Int26_6
}

type textFace struct {
	face  font.Face
	font  *sfnt.Font
	cache map[uint32]*glyphImg // clé : rune<<2 | quart de pixel
	asc   fixed.Int26_6
	desc  fixed.Int26_6
}

type textStyle struct{ main, alt *textFace }

// TextRenderer dessine les TextCmd d'un Canvas dans ses pixels.
type TextRenderer struct {
	sets map[int]*fontSet // une série de tailles de police par échelle (100 = 100 %)
	sym  *sfnt.Font
	mu   sync.Mutex
	buf  sfnt.Buffer
}

type fontSet struct {
	k      float64
	styles [nAllFams][nFonts]textStyle
	built  [nAllFams]bool
}

var (
	trOnce sync.Once
	trInst *TextRenderer
)

// SharedTextRenderer : un seul rendu de texte pour tout le programme (les polices ne sont lues qu'une fois).
func SharedTextRenderer() *TextRenderer {
	trOnce.Do(func() { trInst = newTextRenderer() })
	return trInst
}

func newTextFace(f *sfnt.Font, size float64) *textFace {
	face, err := opentype.NewFace(f, &opentype.FaceOptions{Size: size, DPI: 72, Hinting: font.HintingNone})
	if err != nil {
		return nil
	}
	m := face.Metrics()
	return &textFace{face: face, font: f, cache: map[uint32]*glyphImg{}, asc: m.Ascent, desc: m.Descent}
}

func newTextRenderer() *TextRenderer {
	r := &TextRenderer{sets: map[int]*fontSet{}}
	sym, err := opentype.Parse(fontSymbolData)
	if err != nil {
		return r // sans polices : aucun texte, mais pas de plantage
	}
	r.sym = sym
	r.build(r.set(1), famModern)
	return r
}

// set : les polices pour l'échelle k (créées la première fois)
func (r *TextRenderer) set(k float64) *fontSet {
	key := int(k*100 + 0.5)
	fs := r.sets[key]
	if fs == nil {
		fs = &fontSet{k: float64(key) / 100}
		r.sets[key] = fs
	}
	return fs
}

// build prépare une police (lue seulement la première fois qu'on la choisit)
func (r *TextRenderer) build(fs *fontSet, fam int) {
	if fs.built[fam] || r.sym == nil {
		return
	}
	fs.built[fam] = true
	data := [nAllFams][2][]byte{
		{fontRegularData, fontBoldData},
		{fontSerifData, fontSerifBoldData},
		{fontSymbolData, fontSansBoldData},
		{fontMonoData, fontMonoBoldData},
		{fontRoundData, fontRoundBoldData},
		{fontInterData, fontInterBoldData},
	}[fam]
	reg, e1 := opentype.Parse(data[0])
	bold, e2 := opentype.Parse(data[1])
	if e1 != nil || e2 != nil {
		if fam != famModern {
			r.build(fs, famModern)
			fs.styles[fam] = fs.styles[famModern]
		}
		return
	}
	spec := [nFonts]struct {
		px   float64
		bold bool
	}{{10, true}, {11, true}, {13, false}, {13, true}, {16, true}, {24, true}, {34, true}}
	for i, s := range spec {
		f := reg
		if s.bold {
			f = bold
		}
		px := s.px
		if fam != famModern && fam != famRound && fam != famInter && px >= 13 { // DejaVu est plus large qu'Inter : un peu plus petit pour garder la même place
			px = px * 0.92
		}
		fs.styles[fam][i] = textStyle{main: newTextFace(f, px*fs.k), alt: newTextFace(r.sym, s.px*fs.k)}
	}
}

func (r *TextRenderer) style(k float64, fam, font int) textStyle {
	if fam < 0 || fam >= nAllFams {
		fam = famModern
	}
	fs := r.set(k)
	r.build(fs, fam)
	return fs.styles[fam][font]
}

// glyph : l'image d'une lettre (mise en mémoire), posée à un quart de pixel près
func (r *TextRenderer) glyph(tf *textFace, ru rune, quarter int) *glyphImg {
	key := uint32(ru)<<2 | uint32(quarter)
	if g, ok := tf.cache[key]; ok {
		return g
	}
	g := &glyphImg{}
	dot := fixed.Point26_6{X: fixed.Int26_6(quarter * 16), Y: 0}
	dr, mask, maskp, adv, ok := tf.face.Glyph(dot, ru)
	if ok {
		g.ok = true
		g.advance = adv
		g.dx, g.dy = dr.Min.X, dr.Min.Y
		g.w, g.h = dr.Dx(), dr.Dy()
		if g.w > 0 && g.h > 0 && mask != nil {
			g.alpha = make([]uint8, g.w*g.h)
			for y := 0; y < g.h; y++ {
				for x := 0; x < g.w; x++ {
					_, _, _, a := mask.At(maskp.X+x, maskp.Y+y).RGBA()
					g.alpha[y*g.w+x] = uint8(a >> 8)
				}
			}
		}
	}
	tf.cache[key] = g
	return g
}

// la police qui possède cette lettre (Inter, sinon DejaVu pour les symboles ◀ ▶ ■ …)
func (r *TextRenderer) faceFor(st textStyle, ru rune) *textFace {
	if st.main == nil {
		return nil
	}
	if idx, err := st.main.font.GlyphIndex(&r.buf, ru); err == nil && idx != 0 {
		return st.main
	}
	if st.alt != nil {
		if idx, err := st.alt.font.GlyphIndex(&r.buf, ru); err == nil && idx != 0 {
			return st.alt
		}
	}
	return st.main
}

func (r *TextRenderer) advance(st textStyle, s []rune) fixed.Int26_6 {
	return r.advanceT(st, s, 0)
}

func (r *TextRenderer) advanceT(st textStyle, s []rune, tr fixed.Int26_6) fixed.Int26_6 {
	var w fixed.Int26_6
	for i, ru := range s {
		if i > 0 {
			w += tr
		}
		tf := r.faceFor(st, ru)
		if tf == nil {
			continue
		}
		w += r.glyph(tf, ru, 0).advance
	}
	return w
}

// Draw dessine un texte : une ligne, centrée en hauteur dans son rectangle, "…" si trop long.
func (r *TextRenderer) Draw(c *Canvas, t TextCmd) {
	if t.Font < 0 || t.Font >= nFonts || t.S == "" {
		return
	}
	k := c.sc()
	st := r.style(k, t.Fam, t.Font)
	if st.main == nil {
		return
	}
	// écritures agrandies (Personnalisation) : la plus grande taille qui tient dans la boîte
	if f := textScale(); f > 1 && t.W > 0 {
		rs := []rune(t.S)
		w := fixed.I(int(float64(t.W-bigMargin(t.W))*k + 0.5)) // un texte agrandi garde de l'air sur les bords
		for _, m := range []float64{f, (1 + f) / 2} {
			tr := fixed.Int26_6(textTracking(t) * k * 64) // les lettres espacées restent espacées
			if s2 := r.style(k*m, t.Fam, t.Font); s2.main != nil && r.advanceT(s2, rs, tr) <= w {
				st = s2
				break
			}
		}
	}
	if k != 1 { // la boîte du texte passe aux pixels réels
		x0, y0 := c.px(t.X), c.px(t.Y)
		t.W, t.H = c.px(t.X+t.W)-x0, c.px(t.Y+t.H)-y0
		t.X, t.Y = x0, y0
	}
	rs := []rune(t.S)
	tr := fixed.Int26_6(textTracking(t) * k * 64) // lettres espacées (petites étiquettes en majuscules)
	maxW := fixed.I(t.W)
	if t.W > 0 && tr > 0 && r.advanceT(st, rs, tr) > maxW { // pas la place : lettres moins espacées
		tr = 0
	}
	if t.W > 0 && r.advanceT(st, rs, tr) > maxW {
		ell := []rune{'…'}
		ew := r.advance(st, ell)
		for len(rs) > 0 && r.advanceT(st, rs, tr)+ew+tr > maxW {
			rs = rs[:len(rs)-1]
		}
		rs = append(rs, '…')
	}
	width := r.advanceT(st, rs, tr)
	x := fixed.I(t.X)
	switch t.Align {
	case 1:
		x += (fixed.I(t.W) - width) / 2
	case 2:
		x += fixed.I(t.W) - width
	}
	lineH := st.main.asc + st.main.desc
	base := fixed.I(t.Y) + (fixed.I(t.H)-lineH)/2 + st.main.asc
	by := base.Round()
	cr, cg, cb := int(t.Col>>16&255), int(t.Col>>8&255), int(t.Col&255)
	for _, ru := range rs {
		tf := r.faceFor(st, ru)
		if tf == nil {
			continue
		}
		q := int((x & 63) >> 4) // quart de pixel
		g := r.glyph(tf, ru, q)
		if g.ok && len(g.alpha) > 0 {
			gx := int(x>>6) + g.dx
			gy := by + g.dy
			for yy := 0; yy < g.h; yy++ {
				py := gy + yy
				if py < 0 || py >= c.PH {
					continue
				}
				for xx := 0; xx < g.w; xx++ {
					a := int(g.alpha[yy*g.w+xx])
					if a == 0 {
						continue
					}
					px := gx + xx
					if px < 0 || px >= c.PW {
						continue
					}
					i := py*c.PW + px
					d := c.Pix[i]
					dr, dg, db := int(d>>16&255), int(d>>8&255), int(d&255)
					c.Pix[i] = uint32(dr+((cr-dr)*a+127)/255)<<16 | uint32(dg+((cg-dg)*a+127)/255)<<8 | uint32(db+((cb-db)*a+127)/255)
				}
			}
		}
		x += g.advance + tr
	}
}

// Attach branche ce rendu de texte sur un Canvas (appelé à chaque FlushText).
func (r *TextRenderer) Attach(c *Canvas) {
	c.FlushHook = func(texts []TextCmd) {
		r.mu.Lock()
		for _, t := range texts {
			r.Draw(c, t)
		}
		r.mu.Unlock()
	}
}

var _ = image.Point{}
