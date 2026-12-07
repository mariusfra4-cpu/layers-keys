package main

import "time"

// glassPanel : fenêtre en verre (comme les Paramètres) — l'interface derrière est floutée et assombrie.
// Le fond flouté est gardé en mémoire : tant qu'une fenêtre reste ouverte, l'écran du dessous n'est
// redessiné et reflouté que quelques fois par seconde (au lieu de chaque image) — beaucoup moins de calcul.
func glassPanel(c *Canvas, x, y, w, h int, radius float64, dim float64) {
	key := [7]int{x, y, w, h, int(radius * 100), int(dim * 100), c.PW*100000 + c.PH}
	if c.gSkip && key == c.gKey {
		return // le fond déjà prêt a été recopié par beginGlass
	}
	if dim > 0 {
		c.Rect(0, 0, c.W, c.H, 0x000000, dim)
	}
	c.Blur(x, y, w, h, 7)
	c.gPanel, c.gDim, c.gRad = rect{x, y, w, h}, dim, radius
	fx, fy, fw, fh := float64(x), float64(y), float64(w), float64(h)
	c.Glow(fx, fy+6, fw, fh, radius, 26, 0x000000, 0.55)
	c.RRectGrad(fx, fy, fw, fh, radius, 0x16213a, 0x0a1120, 0.84)
	c.RRectGrad(fx+1, fy+1, fw-2, fh*0.45, radius-1, 0xffffff, 0x0a1120, 0.05) // reflet en haut
	c.RRectStroke(fx, fy, fw, fh, radius, 1, colGold, 0.55)
	c.Rect(x+int(radius), y+1, w-2*int(radius), 1, 0xffffff, 0.12)
	if c.gArmed { // fenêtre ouverte : on garde ce fond pour les images suivantes
		c.gArmed = false
		if len(c.gSnap) != len(c.Pix) {
			c.gSnap = make([]uint32, len(c.Pix))
		}
		copy(c.gSnap, c.Pix)
		c.gKey, c.gOwner, c.gT, c.gOK = key, c.gWant, c.gNow, true
	}
}

// glassAge : durée pendant laquelle le fond d'une fenêtre ouverte est réutilisé (le clavier, lui, est redessiné à chaque image : voir glassLive)
const glassAge = 250 * time.Millisecond

type glassOwner struct {
	ov  *overlay
	gen int
	th  int
}

// beginGlass : au début d'une image avec une fenêtre ouverte. Renvoie true si le fond (écran + flou + verre)
// a été recopié tel quel : il ne faut alors pas redessiner l'écran du dessous.
func (c *Canvas) beginGlass(owner glassOwner, now time.Time) bool {
	c.gSkip, c.gArmed = false, false
	if c.gOK && c.gOwner == owner && len(c.gSnap) == len(c.Pix) && now.Sub(c.gT) >= 0 && now.Sub(c.gT) < glassAge {
		copy(c.Pix, c.gSnap)
		c.gSkip = true
		return true
	}
	c.gArmed, c.gWant, c.gNow = true, owner, now
	return false
}

// endGlass : fin de l'image
func (c *Canvas) endGlass() { c.gSkip, c.gArmed = false, false }

// glassLive : sur un fond recopié, redessine une zone en direct (le clavier) : on part de l'écran du dessous
// net, on dessine, on assombrit comme le reste, puis la fenêtre est remise par-dessus là où elle passe.
func (c *Canvas) glassLive(x, y, w, h int, draw func()) {
	if !c.gSkip || len(c.gBg) != len(c.Pix) {
		return
	}
	cp := func(src []uint32, r rect) {
		x0, y0 := int(float64(r.x)*c.S), int(float64(r.y)*c.S)
		x1, y1 := int(float64(r.x+r.w)*c.S+0.999), int(float64(r.y+r.h)*c.S+0.999)
		if !c.clipBox(&x0, &y0, &x1, &y1) {
			return
		}
		for py := y0; py < y1; py++ {
			copy(c.Pix[py*c.PW+x0:py*c.PW+x1], src[py*c.PW+x0:py*c.PW+x1])
		}
	}
	zone := rect{x, y, w, h}
	cp(c.gBg, zone)
	draw()
	if c.gDim > 0 {
		c.Rect(x, y, w, h, 0x000000, c.gDim)
	}
	// l'ombre de la fenêtre, seulement dans la zone, puis la fenêtre elle-même (gardée telle quelle)
	p := c.gPanel
	x0, y0 := int(float64(x)*c.S), int(float64(y)*c.S)
	x1, y1 := int(float64(x+w)*c.S+0.999), int(float64(y+h)*c.S+0.999)
	c.clip, c.clipOn = [4]int{x0, y0, x1, y1}, true
	c.Glow(float64(p.x), float64(p.y)+6, float64(p.w), float64(p.h), c.gRad, 26, 0x000000, 0.55)
	c.clipOn = false
	ix0, iy0 := max(x, p.x), max(y, p.y)
	ix1, iy1 := min(x+w, p.x+p.w), min(y+h, p.y+p.h)
	if ix0 < ix1 && iy0 < iy1 {
		cp(c.gSnap, rect{ix0, iy0, ix1 - ix0, iy1 - iy0})
	}
}

// glassSaveBg : garde l'écran du dessous, net (avant le flou), pour glassLive
func (c *Canvas) glassSaveBg() {
	if len(c.gBg) != len(c.Pix) {
		c.gBg = make([]uint32, len(c.Pix))
	}
	copy(c.gBg, c.Pix)
}
