package main

// Icônes d'instruments de JB Layer, en traits fins (dessins validés sur la maquette) :
// piano à queue, piano électrique, orgue, lead, synthé, pad, violon et archet, trompette,
// basse, guitare, chœurs, cloches, batterie, autres. Tracés sur une grille de 56×56,
// comme un petit SVG (chemins M L H V C S Z, rectangles, cercles, ellipses).

import (
	"fmt"
	"math"
	"strconv"
	"strings"
)

type lineShape struct {
	kind       byte    // 'p' chemin, 'r' rectangle arrondi, 'c' cercle, 'f' disque plein, 'e' ellipse
	path       string  // chemin (kind 'p')
	x, y, w, h float64 // rectangle / centre et rayons
	r          float64 // arrondi ou rayon
	sw, op     float64 // épaisseur (0 = 2.2) et opacité (0 = 1)
}

var lineIcons = map[int][]lineShape{}

func init() {
	P := func(d string, sw, op float64) lineShape { return lineShape{kind: 'p', path: d, sw: sw, op: op} }
	R := func(x, y, w, h, r, sw, op float64) lineShape {
		return lineShape{kind: 'r', x: x, y: y, w: w, h: h, r: r, sw: sw, op: op}
	}
	C := func(x, y, r, sw float64) lineShape { return lineShape{kind: 'c', x: x, y: y, r: r, sw: sw} }
	F := func(x, y, r float64) lineShape { return lineShape{kind: 'f', x: x, y: y, r: r} }
	E := func(x, y, rx, ry, sw float64) lineShape {
		return lineShape{kind: 'e', x: x, y: y, w: rx, h: ry, sw: sw}
	}
	ticks := func(x0, step, x1 float64, f string, sw float64) []lineShape {
		var s []lineShape
		for x := x0; x <= x1+0.01; x += step {
			s = append(s, P(fmt.Sprintf(f, x), sw, 0))
		}
		return s
	}
	cat := func(parts ...[]lineShape) []lineShape {
		var s []lineShape
		for _, p := range parts {
			s = append(s, p...)
		}
		return s
	}
	one := func(s ...lineShape) []lineShape { return s }

	lineIcons[icKeys] = cat( // piano à queue
		one(P("M6 40V22c0-9 7-16 16-16h6c6 0 8 5 11 9 3 4 9 4 11 9 1 3 0 5 0 7v9z", 0, 0), P("M6 33h44", 0, 0)),
		ticks(10, 5, 45, "M%g 33v7", 1.4),
		one(P("M12 40v6M44 40v6", 0, 0)))
	lineIcons[icUpright] = cat( // piano électrique
		one(R(4, 12, 48, 16, 2.5, 0, 0), P("M4 22h48", 0, 0)),
		ticks(9, 5, 49, "M%g 22v6", 1.3),
		one(P("M10 28l-3 18M46 28l3 18M10 38h36", 0, 0)))
	var org []lineShape
	for _, xy := range [][2]float64{{8, 26}, {15, 18}, {22, 10}, {29, 6}, {36, 12}, {43, 20}, {50, 28}} {
		org = append(org, P(fmt.Sprintf("M%g 44V%g", xy[0], xy[1]), 0, 0), P(fmt.Sprintf("M%g %gh4", xy[0]-2, xy[1]+6), 1.5, 0))
	}
	lineIcons[icOrgan] = cat(org, one(P("M4 44h50", 0, 0), P("M6 49h46", 0, 0)))
	lineIcons[icWave] = cat( // lead
		one(R(4, 16, 48, 26, 3, 0, 0), P("M9 26c3-6 5-6 8 0s5 6 8 0 5-6 8 0", 0, 0), C(42, 23, 3, 1.6), P("M4 34h48", 0, 0)),
		ticks(11, 7, 46, "M%g 34v8", 1.3))
	syn := one(R(3, 14, 50, 28, 3, 0, 0))
	for _, x := range []float64{11, 20, 29} {
		syn = append(syn, C(x, 22, 3.2, 1.6), P(fmt.Sprintf("M%g 22v-3", x), 1.4, 0))
	}
	lineIcons[icSquare] = cat(syn, one(P("M37 18v8M42 18v8M47 18v8", 1.6, 0), P("M3 31h50", 0, 0)), ticks(9, 6, 45, "M%g 31v11", 1.3))
	lineIcons[icCloud] = one( // pad : ondes
		P("M4 28c6-10 10-10 16 0s10 10 16 0 10-10 16 0", 0, 0),
		P("M4 36c6-10 10-10 16 0s10 10 16 0 10-10 16 0", 1.6, 0.6),
		P("M4 20c6-10 10-10 16 0s10 10 16 0 10-10 16 0", 1.2, 0.35))
	lineIcons[icStrings] = one( // violon et archet
		P("M28 3v9", 0, 0), P("M25.5 4.5h5", 1.6, 0),
		P("M23 13h10c1 3-1 6-1 7 4 1 6 4 5 8-1 2-3 3-3 3 4 2 6 6 4 10-2 5-8 7-10 7s-8-2-10-7c-2-4 0-8 4-10 0 0-2-1-3-3-1-4 1-7 5-8 0-1-2-4-1-7z", 0, 0),
		P("M26.5 13v30M29.5 13v30", 1.2, 0), P("M24 44h8", 1.8, 0),
		P("M22.5 27c1 1 1 3 0 4M33.5 27c-1 1-1 3 0 4", 1.3, 0), P("M6 46L48 30", 1.8, 0))
	lineIcons[icBrass] = one( // trompette
		P("M4 26h28", 0, 0), P("M32 26c4 0 8-8 18-12v24c-10-4-14-12-18-12", 0, 0), P("M10 26v-8h16v8", 0, 0),
		P("M14 18v-4M19 18v-4M24 18v-4", 0, 0), P("M10 26c0 8 22 8 22 0", 0, 0), F(4, 26, 1.8))
	lineIcons[icBass] = one(
		P("M28 2v26", 0, 0), P("M25 2h6v7h-6z", 0, 0), P("M23 4h2M23 7h2M31 4h2M31 7h2", 1.4, 0),
		P("M23 27c-7 0-9 6-7 10-4 2-3 13 12 13s16-11 12-13c2-4 0-10-7-10z", 0, 0), P("M23 42h10", 1.8, 0), P("M24 35h8", 1.6, 0))
	lineIcons[icGuitar] = one(
		P("M28 2v22", 0, 0), P("M25 2h6v6h-6z", 0, 0), P("M28 22c-6 0-9 3-8 8-6 3-5 18 8 18s14-15 8-18c1-5-2-8-8-8z", 0, 0),
		C(28, 34, 4, 1.6), P("M24 43h8", 1.8, 0))
	lineIcons[icVoice] = one( // chœurs
		C(16, 18, 5, 0), C(40, 18, 5, 0), C(28, 14, 5.5, 0),
		P("M6 44c0-9 4-14 10-14 3 0 6 2 7 5M50 44c0-9-4-14-10-14-3 0-6 2-7 5", 0, 0), P("M17 46c0-11 5-18 11-18s11 7 11 18", 0, 0))
	lineIcons[icBell] = one( // cloches
		P("M18 10c-6 0-9 6-9 14v8l-4 6h26l-4-6v-8c0-8-3-14-9-14z", 0, 0), F(18, 42, 2.6), P("M18 6v4", 0, 0),
		P("M39 16c-5 0-7 5-7 11v6l-3 5h20l-3-5v-6c0-6-2-11-7-11z", 0, 0), F(39, 42, 2.2),
		P("M39 12v4M10 6c-3 2-5 5-5 8M47 12c3 2 4 4 4 7", 0, 0))
	lineIcons[icDrum] = one( // batterie
		E(28, 34, 12, 12, 0), C(28, 34, 4, 1.5), E(9, 30, 6, 2.5, 0), P("M9 32v14", 0, 0),
		E(48, 20, 7, 2.2, 0), P("M48 22v24", 0, 0), P("M20 16l6-10M36 16l-6-10", 1.8, 0))
	lineIcons[icLayers] = one( // autres : des couches
		R(10, 8, 36, 10, 5, 0, 0.5), R(6, 22, 44, 12, 6, 0, 0), R(12, 38, 32, 9, 4.5, 0, 0.5))
	for _, sh := range lineIcons { // tout est préparé ici : ensuite la table n'est plus que lue (plugin : plusieurs fenêtres)
		for _, s := range sh {
			if s.kind == 'p' {
				parseSVGPath(s.path)
			}
		}
	}
}

// drawLineIcon : dessine une icône en traits fins, centrée en (cx, cy), de largeur s ; faux si inconnue
func drawLineIcon(c *Canvas, kind int, cx, cy, s float64, col uint32, a float64) bool {
	shapes, ok := lineIcons[kind]
	if !ok {
		return false
	}
	k := s / 50 // le dessin occupe environ 50 unités sur 56
	ox, oy := cx-28*k, cy-28*k
	low := lerpColor(col, 0x000000, 0.32) // dégradé vertical : clair en haut, plus sombre en bas
	colAt := func(y float64) uint32 { return lerpColor(col, low, clamp01(y/56)) }
	for _, sh := range shapes {
		sw := sh.sw
		if sw == 0 {
			sw = 2.2
		}
		t := math.Max(0.9, sw*k)
		al := a
		if sh.op > 0 {
			al *= sh.op
		}
		switch sh.kind {
		case 'p':
			for _, pl := range parseSVGPath(sh.path) {
				for i := 1; i < len(pl); i++ {
					p0, p1 := pl[i-1], pl[i]
					c.Line(ox+p0[0]*k, oy+p0[1]*k, ox+p1[0]*k, oy+p1[1]*k, t, colAt((p0[1]+p1[1])/2), al)
				}
			}
		case 'r':
			c.RRectStroke(ox+sh.x*k, oy+sh.y*k, sh.w*k, sh.h*k, sh.r*k, t, colAt(sh.y+sh.h/2), al)
		case 'c':
			c.Ring(ox+sh.x*k, oy+sh.y*k, sh.r*k, t, colAt(sh.y), al)
		case 'f':
			c.Circle(ox+sh.x*k, oy+sh.y*k, sh.r*k, colAt(sh.y), al)
		case 'e':
			n := 28
			var px, py float64
			for i := 0; i <= n; i++ {
				an := float64(i) / float64(n) * 2 * math.Pi
				x, y := sh.x+sh.w*math.Cos(an), sh.y+sh.h*math.Sin(an)
				if i > 0 {
					c.Line(ox+px*k, oy+py*k, ox+x*k, oy+y*k, t, colAt(y), al)
				}
				px, py = x, y
			}
		}
	}
	return true
}

var svgPathCache = map[string][][][2]float64{}

// parseSVGPath : un chemin SVG (M L H V C S Z, absolus ou relatifs) en lignes brisées
func parseSVGPath(d string) [][][2]float64 {
	if pl, ok := svgPathCache[d]; ok {
		return pl
	}
	var toks []string
	cur := ""
	flush := func() {
		if cur != "" {
			toks = append(toks, cur)
			cur = ""
		}
	}
	for _, r := range d {
		switch {
		case strings.ContainsRune("MmLlHhVvCcSsZz", r):
			flush()
			toks = append(toks, string(r))
		case r == '-':
			flush()
			cur = "-"
		case r == ' ' || r == ',':
			flush()
		case r == '.' && strings.Contains(cur, "."):
			flush()
			cur = "."
		default:
			cur += string(r)
		}
	}
	flush()
	var out [][][2]float64
	var line [][2]float64
	x, y, sx, sy := 0.0, 0.0, 0.0, 0.0
	lcx, lcy := 0.0, 0.0 // dernier point de contrôle (pour S)
	cmd := byte('M')
	i := 0
	num := func() float64 {
		v, _ := strconv.ParseFloat(toks[i], 64)
		i++
		return v
	}
	isNum := func() bool { return i < len(toks) && !strings.ContainsAny(toks[i][:1], "MmLlHhVvCcSsZz") }
	bez := func(x1, y1, x2, y2, x3, y3 float64) {
		for s := 1; s <= 10; s++ {
			t := float64(s) / 10
			mt := 1 - t
			px := mt*mt*mt*x + 3*mt*mt*t*x1 + 3*mt*t*t*x2 + t*t*t*x3
			py := mt*mt*mt*y + 3*mt*mt*t*y1 + 3*mt*t*t*y2 + t*t*t*y3
			line = append(line, [2]float64{px, py})
		}
		lcx, lcy = x2, y2
		x, y = x3, y3
	}
	for i < len(toks) {
		if !isNum() {
			cmd = toks[i][0]
			i++
			if cmd == 'Z' || cmd == 'z' {
				line = append(line, [2]float64{sx, sy})
				x, y = sx, sy
				continue
			}
		}
		if !isNum() {
			continue
		}
		rel := cmd >= 'a'
		bx, by := 0.0, 0.0
		if rel {
			bx, by = x, y
		}
		switch cmd | 0x20 {
		case 'm':
			if len(line) > 1 {
				out = append(out, line)
			}
			x, y = bx+num(), by+num()
			sx, sy = x, y
			line = [][2]float64{{x, y}}
			if cmd == 'M' {
				cmd = 'L'
			} else {
				cmd = 'l'
			}
		case 'l':
			x, y = bx+num(), by+num()
			line = append(line, [2]float64{x, y})
		case 'h':
			x = bx + num()
			line = append(line, [2]float64{x, y})
		case 'v':
			y = by + num()
			line = append(line, [2]float64{x, y})
		case 'c':
			x1, y1, x2, y2, x3, y3 := bx+num(), by+num(), bx+num(), by+num(), bx+num(), by+num()
			bez(x1, y1, x2, y2, x3, y3)
			continue
		case 's':
			x1, y1 := 2*x-lcx, 2*y-lcy
			x2, y2, x3, y3 := bx+num(), by+num(), bx+num(), by+num()
			bez(x1, y1, x2, y2, x3, y3)
			continue
		}
		lcx, lcy = x, y
	}
	if len(line) > 1 {
		out = append(out, line)
	}
	svgPathCache[d] = out
	return out
}
