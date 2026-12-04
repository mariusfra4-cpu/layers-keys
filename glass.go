package main

// glassPanel : fenêtre en verre (comme les Paramètres) — l'interface derrière est floutée et assombrie
func glassPanel(c *Canvas, x, y, w, h int, radius float64, dim float64) {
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
}
