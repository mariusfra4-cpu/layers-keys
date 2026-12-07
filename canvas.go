package main

// Petit moteur de dessin 2D lissé (anti-aliasing) écrit à la main :
// il dessine dans un tableau de pixels, donc le même code sert à l'écran Windows
// et aux aperçus de test. Le texte est mis en file d'attente puis dessiné par Windows.

import (
	"math"
	"time"
)

type TextCmd struct {
	X, Y, W, H int
	S          string
	Font       int
	Col        uint32
	Align      int // 0 gauche, 1 centre, 2 droite
	Fam        int // police (famModern, famSerif…), choisie dans la Personnalisation
}

const (
	fontXs  = iota // 10 px gras (petites étiquettes)
	fontSm         // 11 px gras
	fontMd         // 13 px
	fontMdB        // 13 px gras
	fontLg         // 16 px gras
	fontXl         // 24 px gras
	fontHg         // 34 px gras (nom de l'accord)
	nFonts
)

type Canvas struct {
	W, H  int      // taille « logique » : celle que l'interface utilise pour placer ses éléments
	PW    int      // largeur réelle en pixels (taille de l'interface : W×S)
	PH    int      // hauteur réelle en pixels
	S     float64  // échelle (1 = 100 %, 1.25 = 125 %…) : tout est dessiné net à la vraie taille
	Pix   []uint32 // 0x00RRGGBB, PW×PH
	Texts []TextCmd
	// tous les textes déjà affichés (utile pour les aperçus de test)
	AllTexts []TextCmd
	// appelé avec les textes en attente quand on demande de les afficher (aperçus de test, Windows)
	FlushHook func(texts []TextCmd)
	// NoTheme : dessine les vraies couleurs (touches du piano, pastilles de la Personnalisation)
	NoTheme bool
	// dernier flou calculé (la fenêtre des Paramètres le redemande à chaque image : on le réutilise si le fond n'a pas changé)
	blurKey  [6]int
	blurHash uint64
	blurBuf  []uint32
	// fond gardé d'une fenêtre en verre ouverte (voir glass.go)
	gSnap         []uint32
	gBg           []uint32 // écran du dessous net (pour redessiner le clavier en direct)
	gPanel        rect
	gDim          float64
	gRad          float64
	clip          [4]int // zone de dessin limitée (glassLive)
	clipOn        bool
	gKey          [7]int
	gOwner, gWant glassOwner
	gT, gNow      time.Time
	gOK           bool
	gSkip, gArmed bool
	// petits dessins gardés en mémoire (boutons rotatifs…) : voir Memo
	memo map[string]*memoEnt
}

// rawCol : marque une couleur à ne pas faire passer par le thème
const rawCol = 0x01000000

// tc : couleur passée par le thème de l'interface choisi dans la Personnalisation
func (c *Canvas) tc(col uint32) uint32 {
	if col&rawCol != 0 { // couleur marquée « vraie couleur » (couleur d'une piste)
		return col & 0xffffff
	}
	if c.NoTheme || themeIdentity() {
		return col
	}
	return themeColor(col)
}

func NewCanvas(w, h int) *Canvas { return NewCanvasScaled(w, h, 1) }

// NewCanvasScaled : surface logique w×h dessinée à l'échelle s (pixels réels arrondis)
func NewCanvasScaled(w, h int, s float64) *Canvas {
	c := &Canvas{W: w, H: h}
	c.SetScale(s, nil)
	return c
}

// SetScale change l'échelle ; pix (facultatif) = mémoire d'image fournie par le système (PW×PH)
func (c *Canvas) SetScale(s float64, pix []uint32) {
	if s <= 0 {
		s = 1
	}
	c.S = s
	c.PW, c.PH = scaledSize(c.W, s), scaledSize(c.H, s)
	c.gOK, c.memo = false, nil // nouvelle taille : les dessins gardés ne servent plus
	if pix != nil {
		c.Pix = pix
	} else if len(c.Pix) != c.PW*c.PH {
		c.Pix = make([]uint32, c.PW*c.PH)
	}
}

func scaledSize(n int, s float64) int { return int(float64(n)*s + 0.5) }

// sc : échelle effective (1 si non réglée)
func (c *Canvas) sc() float64 {
	if c.S <= 0 {
		return 1
	}
	return c.S
}

// px : coordonnée logique entière → pixel réel
func (c *Canvas) px(v int) int {
	if c.S == 1 || c.S <= 0 {
		return v
	}
	return int(math.Floor(float64(v)*c.S + 0.5))
}

func (c *Canvas) Text(x, y, w, h int, s string, font int, col uint32, align int) {
	col = c.tc(col)
	if s == "" {
		return
	}
	c.Texts = append(c.Texts, TextCmd{x, y, w, h, T(s), font, col, align, curFam()})
}

// TextRaw : texte du musicien (nom de son, de preset, de dossier, de clavier) : jamais traduit
func (c *Canvas) TextRaw(x, y, w, h int, s string, font int, col uint32, align int) {
	col = c.tc(col)
	if s == "" {
		return
	}
	c.Texts = append(c.Texts, TextCmd{x, y, w, h, s, font, col, align, curFam()})
}

// Value : un chiffre ou une valeur (149 ms, +1, 80 %, -3.0 dB)
func (c *Canvas) Value(x, y, w, h int, s string, font int, col uint32, align int) {
	c.Text(x, y, w, h, s, font, col, align)
}

// TextFam : texte dans une police précise (aperçu des polices dans la Personnalisation)
func (c *Canvas) TextFam(x, y, w, h int, s string, font int, col uint32, align, fam int) {
	col = c.tc(col)
	if s == "" {
		return
	}
	c.Texts = append(c.Texts, TextCmd{x, y, w, h, s, font, col, align, fam})
}

func (c *Canvas) FlushText() {
	if c.FlushHook != nil {
		c.FlushHook(c.Texts)
	}
	c.AllTexts = append(c.AllTexts, c.Texts...)
	c.Texts = c.Texts[:0]
}

func mixColor(dst, src uint32, a float64) uint32 {
	if a >= 0.999 {
		return src
	}
	if a <= 0 {
		return dst
	}
	ia := int(a*256 + 0.5)
	dr, dg, db := int(dst>>16&255), int(dst>>8&255), int(dst&255)
	sr, sg, sb := int(src>>16&255), int(src>>8&255), int(src&255)
	r := dr + ((sr-dr)*ia)>>8
	g := dg + ((sg-dg)*ia)>>8
	b := db + ((sb-db)*ia)>>8
	return uint32(r)<<16 | uint32(g)<<8 | uint32(b)
}

func (c *Canvas) blend(x, y int, col uint32, a float64) {
	if x < 0 || y < 0 || x >= c.PW || y >= c.PH {
		return
	}
	i := y*c.PW + x
	c.Pix[i] = mixColor(c.Pix[i], col, a)
}

func (c *Canvas) clipBox(x0, y0, x1, y1 *int) bool {
	l, t, r, b := 0, 0, c.PW, c.PH
	if c.clipOn { // zone de dessin limitée (pixels réels)
		l, t, r, b = max(l, c.clip[0]), max(t, c.clip[1]), min(r, c.clip[2]), min(b, c.clip[3])
	}
	if *x0 < l {
		*x0 = l
	}
	if *y0 < t {
		*y0 = t
	}
	if *x1 > r {
		*x1 = r
	}
	if *y1 > b {
		*y1 = b
	}
	return *x0 < *x1 && *y0 < *y1
}

// rectangle plein (pixels entiers), avec transparence a
func (c *Canvas) Rect(x, y, w, h int, col uint32, a float64) {
	x0, y0 := c.px(x), c.px(y)
	c.rect0(x0, y0, maxi(c.px(x+w)-x0, minPx(w)), maxi(c.px(y+h)-y0, minPx(h)), c.tc(col), a)
}

// une ligne fine d'1 pixel logique reste visible (au moins 1 pixel) à toutes les échelles
func minPx(n int) int {
	if n > 0 {
		return 1
	}
	return 0
}

func (c *Canvas) rect0(x, y, w, h int, col uint32, a float64) {
	x0, y0, x1, y1 := x, y, x+w, y+h
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	if a >= 0.999 {
		for py := y0; py < y1; py++ {
			row := c.Pix[py*c.PW+x0 : py*c.PW+x1]
			for i := range row {
				row[i] = col
			}
		}
		return
	}
	if a <= 0 {
		return
	}
	ia := int(a*256 + 0.5)
	sr, sg, sb := int(col>>16&255), int(col>>8&255), int(col&255)
	for py := y0; py < y1; py++ {
		row := c.Pix[py*c.PW+x0 : py*c.PW+x1]
		for i, d := range row {
			dr, dg, db := int(d>>16&255), int(d>>8&255), int(d&255)
			row[i] = uint32(dr+((sr-dr)*ia)>>8)<<16 | uint32(dg+((sg-dg)*ia)>>8)<<8 | uint32(db+((sb-db)*ia)>>8)
		}
	}
}

// dégradé vertical
func (c *Canvas) VGrad(x, y, w, h int, top, bottom uint32) {
	top, bottom = c.tc(top), c.tc(bottom)
	x0, y0 := c.px(x), c.px(y)
	pw, ph := c.px(x+w)-x0, c.px(y+h)-y0
	for i := 0; i < ph; i++ {
		c.rect0(x0, y0+i, pw, 1, mixColor(top, bottom, float64(i)/float64(maxi(ph-1, 1))), 1)
	}
}

func rrectDist(px, py, cx, cy, hw, hh, r float64) float64 {
	qx := px - cx
	if qx < 0 {
		qx = -qx
	}
	qx -= hw
	qy := py - cy
	if qy < 0 {
		qy = -qy
	}
	qy -= hh
	if qx <= 0 && qy <= 0 {
		if qx > qy {
			return qx - r
		}
		return qy - r
	}
	ox, oy := qx, qy
	if ox < 0 {
		ox = 0
	}
	if oy < 0 {
		oy = 0
	}
	var d float64
	switch {
	case ox == 0:
		d = oy
	case oy == 0:
		d = ox
	default:
		d = math.Sqrt(ox*ox + oy*oy)
	}
	m := qx
	if qy > m {
		m = qy
	}
	if m > 0 {
		m = 0
	}
	return d + m - r
}

// intervalle de pixels entièrement couverts (couverture 1) sur une ligne « droite » d'un rectangle arrondi
func rrectInner(py int, x, y, w, h, r float64) (ia, ib int) {
	fy := float64(py) + 0.5
	if fy < y+r || fy > y+h-r {
		return 0, 0 // ligne dans la zone des coins : calcul complet
	}
	return int(math.Ceil(x + 0.5)), int(math.Floor(x + w - 0.5)) // pixels dont le centre est à plus d'un demi-pixel du bord
}

func cover(d float64) float64 {
	v := 0.5 - d
	if v <= 0 {
		return 0
	}
	if v >= 1 {
		return 1
	}
	return v
}

// colonnes [a, b) dont le centre est dans la partie « droite » du rectangle arrondi (loin des coins)
func midSpan(cx, hw float64, x0, x1 int) (int, int) {
	if hw <= 0 {
		return 0, 0
	}
	a := int(math.Ceil(cx - hw - 0.5))
	b := int(math.Floor(cx+hw-0.5)) + 1
	if a < x0 {
		a = x0
	}
	if b > x1 {
		b = x1
	}
	if b <= a {
		return 0, 0
	}
	return a, b
}

// fond une couleur sur les pixels [a, b) d'une ligne
func (c *Canvas) span(py, a, b int, col uint32, al float64) {
	if al <= 0 || py < 0 || py >= c.PH {
		return
	}
	if a < 0 {
		a = 0
	}
	if b > c.PW {
		b = c.PW
	}
	if a >= b {
		return
	}
	row := c.Pix[py*c.PW+a : py*c.PW+b]
	if al >= 0.999 {
		for i := range row {
			row[i] = col
		}
		return
	}
	ia := int(al*256 + 0.5)
	sr, sg, sb := int(col>>16&255), int(col>>8&255), int(col&255)
	for i, d := range row {
		dr, dg, db := int(d>>16&255), int(d>>8&255), int(d&255)
		row[i] = uint32(dr+((sr-dr)*ia)>>8)<<16 | uint32(dg+((sg-dg)*ia)>>8)<<8 | uint32(db+((sb-db)*ia)>>8)
	}
}

// tronçon de ligne dont la couverture est constante : (début, fin, couverture) ; fin <= début = aucun
func rowSpan(py int, x0, x1 int, x, y, w, h, r, cx, cy, hw, hh float64) (int, int, float64) {
	ia, ib := rrectInner(py, x, y, w, h, r)
	if ib > ia {
		if ia < x0 {
			ia = x0
		}
		if ib > x1 {
			ib = x1
		}
		return ia, ib, 1
	}
	a, b := midSpan(cx, hw, x0, x1)
	if b <= a {
		return 0, 0, 0
	}
	return a, b, cover(rrectDist(float64(a)+0.5, float64(py)+0.5, cx, cy, hw, hh, r))
}

func (c *Canvas) RRect(x, y, w, h, r float64, col uint32, a float64) {
	k := c.sc()
	c.rRectPx(x*k, y*k, w*k, h*k, r*k, col, a)
}

func (c *Canvas) rRectPx(x, y, w, h, r float64, col uint32, a float64) {
	col = c.tc(col)
	if r > w/2 {
		r = w / 2
	}
	if r > h/2 {
		r = h / 2
	}
	cx, cy := x+w/2, y+h/2
	hw, hh := w/2-r, h/2-r
	x0, y0 := int(math.Floor(x))-1, int(math.Floor(y))-1
	x1, y1 := int(math.Ceil(x+w))+1, int(math.Ceil(y+h))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		sa, sb, scv := rowSpan(py, x0, x1, x, y, w, h, r, cx, cy, hw, hh)
		for px := x0; px < x1; px++ {
			if px == sa && sb > sa {
				c.span(py, sa, sb, col, a*scv)
				px = sb - 1
				continue
			}
			cv := cover(rrectDist(float64(px)+0.5, float64(py)+0.5, cx, cy, hw, hh, r))
			if cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

// contour d'épaisseur t, dessiné à l'intérieur du rectangle
func (c *Canvas) RRectStroke(x, y, w, h, r, t float64, col uint32, a float64) {
	k := c.sc()
	c.rRectStrokePx(x*k, y*k, w*k, h*k, r*k, t*k, col, a)
}

func (c *Canvas) rRectStrokePx(x, y, w, h, r, t float64, col uint32, a float64) {
	col = c.tc(col)
	ix, iy, iw, ih := x+t/2, y+t/2, w-t, h-t
	ir := r - t/2
	if ir < 0 {
		ir = 0
	}
	if ir > iw/2 {
		ir = iw / 2
	}
	if ir > ih/2 {
		ir = ih / 2
	}
	cx, cy := ix+iw/2, iy+ih/2
	hw, hh := iw/2-ir, ih/2-ir
	x0, y0 := int(math.Floor(x))-1, int(math.Floor(y))-1
	x1, y1 := int(math.Ceil(x+w))+1, int(math.Ceil(y+h))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	band := int(math.Ceil(t)) + 2
	for py := y0; py < y1; py++ {
		fy := float64(py) + 0.5
		straight := fy > y+r && fy < y+h-r && fy > y+t+1 && fy < y+h-t-1
		ma, mb := 0, 0
		mcv := 0.0
		if !straight && math.Abs(fy-cy) > hh { // bord haut ou bas : la partie centrale a une couverture constante
			if ma, mb = midSpan(cx, hw, x0, x1); mb > ma {
				mcv = cover(math.Abs(rrectDist(float64(ma)+0.5, fy, cx, cy, hw, hh, ir)) - t/2)
			}
		}
		for px := x0; px < x1; px++ {
			if straight && px == x0+band {
				px = maxi(x1-band, px) - 1 // on saute l'intérieur : rien à dessiner
				continue
			}
			if px == ma && mb > ma {
				c.span(py, ma, mb, col, a*mcv)
				px = mb - 1
				continue
			}
			d := math.Abs(rrectDist(float64(px)+0.5, float64(py)+0.5, cx, cy, hw, hh, ir)) - t/2
			if cv := cover(d); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

func (c *Canvas) Circle(cx, cy, r float64, col uint32, a float64) {
	k := c.sc()
	c.circlePx(cx*k, cy*k, r*k, col, a)
}

func (c *Canvas) circlePx(cx, cy, r float64, col uint32, a float64) {
	col = c.tc(col)
	x0, y0 := int(math.Floor(cx-r))-1, int(math.Floor(cy-r))-1
	x1, y1 := int(math.Ceil(cx+r))+1, int(math.Ceil(cy+r))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		for px := x0; px < x1; px++ {
			dx, dy := float64(px)+0.5-cx, float64(py)+0.5-cy
			if cv := cover(math.Sqrt(dx*dx+dy*dy) - r); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

func (c *Canvas) Ring(cx, cy, r, t float64, col uint32, a float64) {
	k := c.sc()
	c.ringPx(cx*k, cy*k, r*k, t*k, col, a)
}

func (c *Canvas) ringPx(cx, cy, r, t float64, col uint32, a float64) {
	col = c.tc(col)
	x0, y0 := int(math.Floor(cx-r-t))-1, int(math.Floor(cy-r-t))-1
	x1, y1 := int(math.Ceil(cx+r+t))+1, int(math.Ceil(cy+r+t))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		for px := x0; px < x1; px++ {
			dx, dy := float64(px)+0.5-cx, float64(py)+0.5-cy
			if cv := cover(math.Abs(math.Sqrt(dx*dx+dy*dy)-r) - t/2); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

// arc de cercle (angles en radians, sens horaire à l'écran, a1 > a0), extrémités arrondies
func (c *Canvas) Arc(cx, cy, r, a0, a1, t float64, col uint32, a float64) {
	k := c.sc()
	c.arcPx(cx*k, cy*k, r*k, a0, a1, t*k, col, a)
}

func (c *Canvas) arcPx(cx, cy, r, a0, a1, t float64, col uint32, a float64) {
	col = c.tc(col)
	if a1 < a0 {
		a0, a1 = a1, a0
	}
	span := a1 - a0
	if span <= 0 {
		return
	}
	x0, y0 := int(math.Floor(cx-r-t))-1, int(math.Floor(cy-r-t))-1
	x1, y1 := int(math.Ceil(cx+r+t))+1, int(math.Ceil(cy+r+t))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	e0x, e0y := cx+r*math.Cos(a0), cy+r*math.Sin(a0)
	e1x, e1y := cx+r*math.Cos(a1), cy+r*math.Sin(a1)
	for py := y0; py < y1; py++ {
		for px := x0; px < x1; px++ {
			fx, fy := float64(px)+0.5, float64(py)+0.5
			dx, dy := fx-cx, fy-cy
			rel := math.Atan2(dy, dx) - a0
			rel = math.Mod(rel, twoPi)
			if rel < 0 {
				rel += twoPi
			}
			var d float64
			if rel <= span || span >= twoPi {
				d = math.Abs(math.Sqrt(dx*dx+dy*dy) - r)
			} else {
				d = math.Min(math.Hypot(fx-e0x, fy-e0y), math.Hypot(fx-e1x, fy-e1y))
			}
			if cv := cover(d - t/2); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

// segment d'épaisseur t, extrémités arrondies
func (c *Canvas) Line(ax, ay, bx, by, t float64, col uint32, a float64) {
	k := c.sc()
	c.linePx(ax*k, ay*k, bx*k, by*k, t*k, col, a)
}

func (c *Canvas) linePx(ax, ay, bx, by, t float64, col uint32, a float64) {
	col = c.tc(col)
	x0, y0 := int(math.Floor(math.Min(ax, bx)-t))-1, int(math.Floor(math.Min(ay, by)-t))-1
	x1, y1 := int(math.Ceil(math.Max(ax, bx)+t))+1, int(math.Ceil(math.Max(ay, by)+t))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	vx, vy := bx-ax, by-ay
	l2 := vx*vx + vy*vy
	for py := y0; py < y1; py++ {
		for px := x0; px < x1; px++ {
			fx, fy := float64(px)+0.5-ax, float64(py)+0.5-ay
			h := 0.0
			if l2 > 0 {
				h = math.Max(0, math.Min(1, (fx*vx+fy*vy)/l2))
			}
			d := math.Hypot(fx-vx*h, fy-vy*h)
			if cv := cover(d - t/2); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

// ---------------------------------------------------------------- effets « réalistes »

func lerpColor(a, b uint32, t float64) uint32 { return mixColor(a, b, clamp01(t)) }

// rectangle arrondi rempli d'un dégradé vertical (top en haut, bottom en bas)
func (c *Canvas) RRectGrad(x, y, w, h, r float64, top, bottom uint32, a float64) {
	k := c.sc()
	c.rRectGradPx(x*k, y*k, w*k, h*k, r*k, top, bottom, a)
}

func (c *Canvas) rRectGradPx(x, y, w, h, r float64, top, bottom uint32, a float64) {
	top, bottom = c.tc(top), c.tc(bottom)
	if r > w/2 {
		r = w / 2
	}
	if r > h/2 {
		r = h / 2
	}
	cx, cy := x+w/2, y+h/2
	hw, hh := w/2-r, h/2-r
	x0, y0 := int(math.Floor(x))-1, int(math.Floor(y))-1
	x1, y1 := int(math.Ceil(x+w))+1, int(math.Ceil(y+h))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		col := lerpColor(top, bottom, (float64(py)+0.5-y)/h)
		sa, sb, scv := rowSpan(py, x0, x1, x, y, w, h, r, cx, cy, hw, hh)
		for px := x0; px < x1; px++ {
			if px == sa && sb > sa {
				c.span(py, sa, sb, col, a*scv)
				px = sb - 1
				continue
			}
			if cv := cover(rrectDist(float64(px)+0.5, float64(py)+0.5, cx, cy, hw, hh, r)); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

// rectangle arrondi rempli d'un dégradé horizontal
func (c *Canvas) RRectHGrad(x, y, w, h, r float64, left, right uint32, a float64) {
	k := c.sc()
	c.rRectHGradPx(x*k, y*k, w*k, h*k, r*k, left, right, a)
}

func (c *Canvas) rRectHGradPx(x, y, w, h, r float64, left, right uint32, a float64) {
	left, right = c.tc(left), c.tc(right)
	if r > w/2 {
		r = w / 2
	}
	if r > h/2 {
		r = h / 2
	}
	cx, cy := x+w/2, y+h/2
	hw, hh := w/2-r, h/2-r
	x0, y0 := int(math.Floor(x))-1, int(math.Floor(y))-1
	x1, y1 := int(math.Ceil(x+w))+1, int(math.Ceil(y+h))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		sa, sb, scv := rowSpan(py, x0, x1, x, y, w, h, r, cx, cy, hw, hh)
		for px := x0; px < x1; px++ {
			if px == sa && sb > sa {
				if scv > 0 {
					for k := sa; k < sb; k++ {
						c.blend(k, py, lerpColor(left, right, (float64(k)+0.5-x)/w), a*scv)
					}
				}
				px = sb - 1
				continue
			}
			if cv := cover(rrectDist(float64(px)+0.5, float64(py)+0.5, cx, cy, hw, hh, r)); cv > 0 {
				c.blend(px, py, lerpColor(left, right, (float64(px)+0.5-x)/w), a*cv)
			}
		}
	}
}

// halo lumineux (ou ombre si la couleur est sombre) autour d'un rectangle arrondi
func (c *Canvas) Glow(x, y, w, h, r, spread float64, col uint32, a float64) {
	k := c.sc()
	c.glowPx(x*k, y*k, w*k, h*k, r*k, spread*k, col, a)
}

func (c *Canvas) glowPx(x, y, w, h, r, spread float64, col uint32, a float64) {
	col = c.tc(col)
	if r > w/2 {
		r = w / 2
	}
	if r > h/2 {
		r = h / 2
	}
	cx, cy := x+w/2, y+h/2
	hw, hh := w/2-r, h/2-r
	x0, y0 := int(math.Floor(x-spread))-1, int(math.Floor(y-spread))-1
	x1, y1 := int(math.Ceil(x+w+spread))+1, int(math.Ceil(y+h+spread))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		ia, ib := rrectInner(py, x, y, w, h, r)
		ma, mb := 0, 0
		var md float64
		if ib <= ia { // ligne dans la zone des coins : la partie centrale a une distance constante
			if ma, mb = midSpan(cx, hw, x0, x1); mb > ma {
				md = rrectDist(float64(ma)+0.5, float64(py)+0.5, cx, cy, hw, hh, r)
			}
		}
		for px := x0; px < x1; px++ {
			if px == ia && ib > ia { // l'intérieur de la forme n'a pas de halo
				px = ib - 1
				continue
			}
			if px == ma && mb > ma {
				if md > 0 && md < spread {
					f := 1 - md/spread
					c.span(py, ma, mb, col, a*f*f)
				}
				px = mb - 1
				continue
			}
			d := rrectDist(float64(px)+0.5, float64(py)+0.5, cx, cy, hw, hh, r)
			if d <= 0 || d >= spread {
				continue
			}
			f := 1 - d/spread
			c.blend(px, py, col, a*f*f)
		}
	}
}

// halo rond
func (c *Canvas) GlowCircle(cx, cy, r, spread float64, col uint32, a float64) {
	k := c.sc()
	c.glowCirclePx(cx*k, cy*k, r*k, spread*k, col, a)
}

func (c *Canvas) glowCirclePx(cx, cy, r, spread float64, col uint32, a float64) {
	col = c.tc(col)
	x0, y0 := int(math.Floor(cx-r-spread))-1, int(math.Floor(cy-r-spread))-1
	x1, y1 := int(math.Ceil(cx+r+spread))+1, int(math.Ceil(cy+r+spread))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	for py := y0; py < y1; py++ {
		for px := x0; px < x1; px++ {
			dx, dy := float64(px)+0.5-cx, float64(py)+0.5-cy
			d := math.Sqrt(dx*dx+dy*dy) - r
			if d <= 0 || d >= spread {
				continue
			}
			f := 1 - d/spread
			c.blend(px, py, col, a*f*f)
		}
	}
}

// triangle plein (pour les icônes)
func (c *Canvas) Tri(ax, ay, bx, by, cx, cy float64, col uint32, a float64) {
	k := c.sc()
	c.triPx(ax*k, ay*k, bx*k, by*k, cx*k, cy*k, col, a)
}

func (c *Canvas) triPx(ax, ay, bx, by, cx, cy float64, col uint32, a float64) {
	col = c.tc(col)
	x0, y0 := int(math.Floor(math.Min(ax, math.Min(bx, cx))))-1, int(math.Floor(math.Min(ay, math.Min(by, cy))))-1
	x1, y1 := int(math.Ceil(math.Max(ax, math.Max(bx, cx))))+1, int(math.Ceil(math.Max(ay, math.Max(by, cy))))+1
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	edge := func(px, py, x0, y0, x1, y1 float64) float64 {
		l := math.Hypot(x1-x0, y1-y0)
		if l == 0 {
			return 0
		}
		return ((x1-x0)*(py-y0) - (y1-y0)*(px-x0)) / l
	}
	sign := 1.0
	if edge(cx, cy, ax, ay, bx, by) < 0 {
		sign = -1
	}
	for py := y0; py < y1; py++ {
		for px := x0; px < x1; px++ {
			fx, fy := float64(px)+0.5, float64(py)+0.5
			d := math.Min(math.Min(sign*edge(fx, fy, ax, ay, bx, by), sign*edge(fx, fy, bx, by, cx, cy)), sign*edge(fx, fy, cx, cy, ax, ay))
			if cv := clamp01(d + 0.5); cv > 0 {
				c.blend(px, py, col, a*cv)
			}
		}
	}
}

// Blur : flou de ce qui est déjà dessiné dans le rectangle (effet « verre dépoli » derrière une fenêtre).
// Calculé sur une image 4 fois plus petite (moyenne glissante, deux passes), puis agrandie en douceur : rapide.
func (c *Canvas) Blur(x, y, w, h int, radius float64) {
	x0, y0, x1, y1 := c.px(x), c.px(y), c.px(x+w), c.px(y+h)
	if !c.clipBox(&x0, &y0, &x1, &y1) {
		return
	}
	const f = 4
	W, H := x1-x0, y1-y0
	// empreinte du fond (un pixel sur 5) : s'il n'a pas changé, on recopie le flou déjà calculé
	var hsh uint64 = 1469598103934665603
	for py := y0; py < y1; py += 3 {
		row := c.Pix[py*c.PW+x0 : py*c.PW+x1]
		for i := py % 5; i < len(row); i += 5 {
			hsh = (hsh ^ uint64(row[i])) * 1099511628211
		}
	}
	key := [6]int{x0, y0, x1, y1, int(radius * 100), c.PW}
	if key == c.blurKey && hsh == c.blurHash && len(c.blurBuf) == W*H {
		for py := 0; py < H; py++ {
			copy(c.Pix[(y0+py)*c.PW+x0:(y0+py)*c.PW+x1], c.blurBuf[py*W:py*W+W])
		}
		return
	}
	defer func() {
		if len(c.blurBuf) != W*H {
			c.blurBuf = make([]uint32, W*H)
		}
		for py := 0; py < H; py++ {
			copy(c.blurBuf[py*W:py*W+W], c.Pix[(y0+py)*c.PW+x0:(y0+py)*c.PW+x1])
		}
		c.blurKey, c.blurHash = key, hsh
	}()
	sw, sh := (W+f-1)/f, (H+f-1)/f
	if sw < 2 || sh < 2 {
		return
	}
	r := maxi(int(radius*c.sc()/f+0.5), 1)
	small := make([]uint32, sw*sh)
	// réduction : moyenne de chaque carré f×f
	for sy := 0; sy < sh; sy++ {
		for sx := 0; sx < sw; sx++ {
			var tr, tg, tb, n int
			for yy := sy * f; yy < mini(sy*f+f, H); yy++ {
				row := c.Pix[(y0+yy)*c.PW+x0:]
				for xx := sx * f; xx < mini(sx*f+f, W); xx++ {
					p := row[xx]
					tr += int(p >> 16 & 255)
					tg += int(p >> 8 & 255)
					tb += int(p & 255)
					n++
				}
			}
			small[sy*sw+sx] = uint32(tr/n)<<16 | uint32(tg/n)<<8 | uint32(tb/n)
		}
	}
	tmp := make([]uint32, maxi(sw, sh))
	for it := 0; it < 2; it++ {
		for sy := 0; sy < sh; sy++ {
			row := small[sy*sw : sy*sw+sw]
			copy(tmp, row)
			boxLine(tmp[:sw], row, 1, r)
		}
		for sx := 0; sx < sw; sx++ {
			for i := 0; i < sh; i++ {
				tmp[i] = small[i*sw+sx]
			}
			boxLine(tmp[:sh], small[sx:], sw, r)
		}
	}
	// agrandissement bilinéaire (en 1/256)
	for py := 0; py < H; py++ {
		fy := (py*256+128)/f - 128
		if fy < 0 {
			fy = 0
		}
		iy, wy := fy>>8, fy&255
		iy2 := mini(iy+1, sh-1)
		r0, r1 := small[iy*sw:], small[iy2*sw:]
		out := c.Pix[(y0+py)*c.PW+x0:]
		for px := 0; px < W; px++ {
			fx := (px*256+128)/f - 128
			if fx < 0 {
				fx = 0
			}
			ix, wx := fx>>8, fx&255
			ix2 := mini(ix+1, sw-1)
			a, b, cc, d := r0[ix], r0[ix2], r1[ix], r1[ix2]
			ch := func(sh uint) uint32 {
				t := int(a>>sh&255)*(256-wx) + int(b>>sh&255)*wx
				u := int(cc>>sh&255)*(256-wx) + int(d>>sh&255)*wx
				return uint32((t*(256-wy) + u*wy) >> 16)
			}
			out[px] = ch(16)<<16 | ch(8)<<8 | ch(0)
		}
	}
}

// boxLine : moyenne glissante de rayon r de in, écrite dans out (pas = stride) ; les bords sont répétés
func boxLine(in []uint32, out []uint32, stride, r int) {
	n := len(in)
	if n == 0 {
		return
	}
	d := 2*r + 1
	var sr, sg, sb int
	for i := -r; i <= r; i++ {
		p := in[clamp(i, 0, n-1)]
		sr += int(p >> 16 & 255)
		sg += int(p >> 8 & 255)
		sb += int(p & 255)
	}
	for i := 0; i < n; i++ {
		out[i*stride] = uint32(sr/d)<<16 | uint32(sg/d)<<8 | uint32(sb/d)
		a := in[maxi(i-r, 0)]
		j := i + r + 1
		if j > n-1 {
			j = n - 1
		}
		b := in[j]
		sr += int(b>>16&255) - int(a>>16&255)
		sg += int(b>>8&255) - int(a>>8&255)
		sb += int(b&255) - int(a&255)
	}
}
