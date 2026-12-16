package main

import (
	"fmt"
	"strings"
	"time"
)

// Outils de scène (barre du bas) : TONALITÉ générale, FONDU de fin de morceau, VERROU de l'écran et l'heure.

const fadeDur = 3 * time.Second

// tonalité générale : décale toutes les pistes d'un coup (le chanteur change de ton)
func (u *UI) setTonal(t int) {
	t = clamp(t, -12, 12)
	u.with(func() { u.eng.transpose = t })
	u.markDirty()
}

// fondu : le volume général descend en douceur, puis tout s'arrête et le volume revient
func (u *UI) startFade() {
	if u.fadeOn {
		u.fadeOn = false
		u.with(func() { u.eng.master = u.fadeFrom })
		return
	}
	u.fadeOn, u.fadeT0, u.fadeFrom = true, u.now(), u.eng.master
}

func (u *UI) tickFade() {
	if !u.fadeOn {
		return
	}
	k := 1 - float64(u.now().Sub(u.fadeT0))/float64(fadeDur)
	if k <= 0 {
		u.fadeOn = false
		u.PanicAll()
		u.with(func() { u.eng.master = u.fadeFrom })
		return
	}
	u.with(func() { u.eng.master = u.fadeFrom * k * k })
	u.host.Invalidate()
}

// écran verrouillé : seuls le clavier, les presets, TOUT ARRÊTER et les outils de scène répondent
func lockAllows(id string) bool {
	switch id {
	case "keys", "stopall", "lock", "fade", "tonal-", "tonal+", "wheelPitch", "wheelMod":
		return true
	}
	return strings.HasPrefix(id, "preset") && !strings.Contains(id, "save")
}

func (u *UI) drawLiveBar(c *Canvas, x int) {
	y := 712
	// tonalité
	c.Text(x, y, 66, 26, T("TONALITÉ"), fontXs, colText2, 0)
	t := u.eng.transpose
	txt := u.namer.Names[0]
	if t != 0 {
		txt = fmt.Sprintf("%+d  ·  %s", t, u.namer.Names[((t%12)+12)%12])
	}
	u.stepper(c, "tonal", x+68, y, 124, 26, txt, func() { u.setTonal(t - 1) }, func() { u.setTonal(t + 1) })
	if t != 0 {
		c.RRectStroke(float64(x+68), float64(y), 124, 26, 7, 1.2, colGold, 0.9)
	}

	// fondu
	fr := rect{866, y, 92, 26}
	lbl := T("FONDU")
	if u.fadeOn {
		lbl = T("ANNULER")
		k := clamp01(float64(u.now().Sub(u.fadeT0)) / float64(fadeDur))
		c.RRect(float64(fr.x), float64(fr.y), float64(fr.w), float64(fr.h), 7, 0x1a2538, 1)
		c.RRect(float64(fr.x), float64(fr.y), float64(fr.w)*(1-k), float64(fr.h), 7, colGold, 0.35)
		c.RRectStroke(float64(fr.x), float64(fr.y), float64(fr.w), float64(fr.h), 7, 1.2, colGold, 1)
		c.Text(fr.x, fr.y, fr.w, fr.h, lbl, fontSm, colGoldHi, 1)
		u.reg(region{r: fr, id: "fade", down: func(int, int) { u.startFade() }})
	} else {
		u.button(c, "fade", fr, lbl, false, fontSm, u.startFade)
		c.Text(fr.x+fr.w-22, fr.y, 18, fr.h, "↘", fontSm, colText2, 1)
	}

	// verrou
	lr := rect{966, y, 104, 26}
	ll := T("VERROU")
	if u.locked {
		ll = T("VERROUILLÉ")
	}
	u.buttonC(c, "lock", lr, "    "+ll, u.locked, colGold, colDark, fontSm, func() {
		u.locked = !u.locked
		if u.locked {
			u.Toast(T("Écran verrouillé : seuls le clavier et les presets répondent"))
		}
	})
	lc := uint32(colText2)
	if u.locked {
		lc = colDark
	}
	drawLock(c, float64(lr.x+16), float64(lr.y+13), lc)

	// heure
	now := u.now()
	c.RRectGrad(1078, float64(y), 106, 26, 7, 0x070b12, 0x0e1623, 1)
	c.RRectStroke(1078, float64(y), 106, 26, 7, 1, 0x26364f, 0.8)
	c.Text(1078, y, 106, 26, now.Format("15:04"), fontMdB, colText, 1)
}
