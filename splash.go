package main

// Écran d'ouverture de JB Layer : le logo descend, puis une ligne se remplit pendant que les sons
// du preset se chargent (« Preset 1 · Grand Piano … 64 % »), jusqu'à 100 %, et l'interface apparaît.
// Il ne bloque jamais : un son introuvable laisse quand même la ligne aller à 100 % (le message reste
// sur la piste), au bout de splashMax tout s'ouvre, et un clic ou une touche ferme l'écran tout de suite.
// Dans le plugin, l'écran s'affiche dans la fenêtre du plugin.

import (
	"fmt"
	"math"
	"time"
)

const (
	splashLogo = 650 * time.Millisecond  // descente du logo
	splashMin  = 1500 * time.Millisecond // durée minimale (le temps de lire)
	splashMax  = 12 * time.Second        // au-delà, l'interface s'ouvre quoi qu'il arrive
	splashFade = 350 * time.Millisecond  // fondu de sortie
)

// jbRenamed : la configuration vient de Layers Keys (avant JB Layer) : un message le dit une fois
var jbRenamed bool

type splashState struct {
	t0    time.Time // première image
	done  time.Time // chargement terminé (début du fondu)
	off   bool      // écran fermé
	pct   float64   // pourcentage affiché (il ne recule jamais)
	label string    // « Preset 1 · Grand Piano »
}

func (u *UI) splashActive() bool { return !u.splash.off }

// splashSkip : un clic ou une touche ferme l'écran d'ouverture
func (u *UI) splashSkip() {
	if !u.splash.off {
		u.splash.off = true
		u.bgGen++
		u.host.Invalidate()
	}
}

// splashProgress : la part du chargement faite (0…1) et le nom du son en cours
func (u *UI) splashProgress() (float64, string, bool) {
	total, left := 0, 0
	cur := ""
	u.mu.Lock()
	for i := 0; i < nCh; i++ {
		if u.srcCfg[i].Kind == "" {
			continue
		}
		total++
		if u.loading[i] {
			left++
			if cur == "" {
				cur = soundName(u.srcCfg[i].Name)
				if cur == "" {
					cur = baseNoExt(u.srcCfg[i].File)
				}
			}
		}
	}
	u.mu.Unlock()
	if cur == "" {
		for i := nCh - 1; i >= 0; i-- {
			if _, n, _ := u.eng.ChInfo(i); n != "" && u.srcCfg[i].Kind != "" {
				cur = soundName(n)
				break
			}
		}
	}
	if total == 0 {
		return 1, cur, true
	}
	return float64(total-left) / float64(total), cur, left == 0
}

func (u *UI) drawSplash(c *Canvas) {
	s := &u.splash
	now := time.Now()
	if s.t0.IsZero() {
		s.t0 = now
	}
	el := now.Sub(s.t0)
	frac, cur, ready := u.splashProgress()
	// la ligne avance avec le chargement, sans sauter : elle suit aussi le temps pour ne jamais rester figée
	target := math.Min(0.92, frac*0.92+0.08*math.Min(1, el.Seconds()/1.2))
	if el > splashLogo {
		target = math.Max(target, math.Min(0.6, (el-splashLogo).Seconds()/2.5))
	}
	if ready && el >= splashMin || el >= splashMax {
		target = 1
	}
	s.pct += (target - s.pct) * 0.18
	if target == 1 && s.pct > 0.995 {
		s.pct = 1
	}
	if s.pct >= 1 && s.done.IsZero() {
		s.done = now
	}
	fade := 1.0
	if !s.done.IsZero() {
		fade = 1 - float64(now.Sub(s.done))/float64(splashFade)
		if fade <= 0 {
			s.off = true
			u.bgGen++
			return
		}
	}
	pn := u.presetLabel()
	if cur != "" {
		s.label = pn + " · " + cur
	} else {
		s.label = pn
	}

	W, H := float64(c.W), float64(c.H)
	_ = W
	bg := uint32(0x05070c)
	raw(c, func() {
		c.Rect(0, 0, c.W, c.H, bg, fade)
	})
	// le logo descend avec un léger rebond amorti
	p := math.Min(1, float64(el)/float64(splashLogo))
	ease := 1 - math.Pow(1-p, 3)
	ly := H/2 - 150 + 70*ease
	la := math.Min(1, p*1.6) * fade
	ls := 2.4
	lx := W/2 - 22*ls
	if la > 0.01 {
		drawLogoA(c, lx, ly, ls, la)
	}
	tc := func(col uint32, a float64) uint32 { return lerpColor(bg, col, a) | rawCol }
	ty := int(ly + 34*ls + 18)
	jbW := textWidth("JB", fontHg)
	lw := textWidth("LAYER", fontXl)
	tx := c.W/2 - (jbW+10+lw)/2
	c.TextRaw(tx, ty, jbW+4, 44, "JB", fontHg, tc(0xf4f7fb, la), 0)
	c.TextRaw(tx+jbW+10, ty+6, lw+6, 36, "LAYER", fontXl, tc(0xaeb8c8, la), 0)
	c.TextRaw(0, ty+46, c.W, 16, "BY JB PRAISE", fontXs, tc(0x8a95a8, la), 1)

	// ligne de chargement
	if el > splashLogo/2 {
		a := math.Min(1, float64(el-splashLogo/2)/float64(300*time.Millisecond)) * fade
		bw, by := 420.0, float64(ty+92)
		bx := W/2 - bw/2
		raw(c, func() {
			c.RRect(bx, by, bw, 3, 1.5, 0x1b2230, a)
			if s.pct > 0.003 {
				c.Glow(bx, by, bw*s.pct, 3, 1.5, 6, 0xdfe6f2, 0.25*a)
				c.RRectHGrad(bx, by, bw*s.pct, 3, 1.5, 0x8e99ab, 0xffffff, a)
			}
		})
		pt := fmt.Sprintf("%d %%", int(math.Round(s.pct*100)))
		c.TextRaw(int(bx), int(by)+10, int(bw)-50, 14, s.label, fontXs, tc(0x8a95a8, a), 0)
		c.TextRaw(int(bx+bw)-50, int(by)+10, 50, 14, pt, fontXs, tc(0xdfe6f2, a), 2)
	}
}

// drawLogoA : le logo avec une transparence (fondu de l'écran d'ouverture)
func drawLogoA(c *Canvas, x, y, s, a float64) {
	bars := []struct{ dx, w float64 }{{8, 30}, {0, 44}, {5, 36}, {12, 22}}
	raw(c, func() {
		for k, b := range bars {
			by := y + float64(k)*9*s
			if k == 1 {
				c.RRectHGrad(x+b.dx*s, by, b.w*s, 7*s, 3.5*s, 0xffffff, 0x8e99ab, a)
				continue
			}
			c.RRectHGrad(x+b.dx*s, by, b.w*s, 6*s, 3*s, 0x6b7588, 0x2c3442, a)
		}
	})
}

// presetLabel : le nom du preset en cours (« Preset 1 » ou le nom donné par le musicien)
func (u *UI) presetLabel() string {
	i := u.cfg.Cur
	if i >= 0 && i < len(u.cfg.Presets) && presetNamed(i, u.cfg.Presets[i].Name) {
		return u.cfg.Presets[i].Name
	}
	return Tf("Preset %d", i+1)
}
