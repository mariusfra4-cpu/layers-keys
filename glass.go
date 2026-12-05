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

// glassAge : durée pendant laquelle le fond d'une fenêtre ouverte est réutilisé (4 rafraîchissements par seconde : derrière le flou, ça ne se voit pas)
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
