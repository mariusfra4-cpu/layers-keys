package main

import "math"

// Taille de l'interface : tout est dessiné à la vraie taille (net), l'interface garde sa disposition 1200×744.

// choix proposés dans les Paramètres : 0 = Auto (la plus grande taille qui tient sur l'écran, jusqu'à 150 %)
var uiScaleChoices = []int{0, 100, 125, 150}

// pickUIScale : échelle pour un choix, une place disponible (pixels réels) et la densité de l'écran (1 = 96 ppp)
func pickUIScale(choice int, dpi, availW, availH float64) float64 {
	if !(dpi > 0) {
		dpi = 1
	}
	fit := math.Min(availW/WinW, availH/WinH)
	s := math.Min(1.5*dpi, fit)
	if choice > 0 {
		s = math.Min(float64(choice)/100*dpi, fit)
	}
	if !(s >= 0.3) { // écran inconnu : taille normale
		s = dpi
	}
	return math.Floor(s*100) / 100
}

// fitIn : échelle (au centième) pour qu'une interface tienne dans w×h ; tolère l'arrondi des pixels de la fenêtre
func fitIn(w, h float64) float64 {
	x := math.Min(w/WinW, h/WinH)
	r := math.Round(x*100) / 100
	if r > x+0.002 {
		r -= 0.01
	}
	return r
}

// ScaleHost : la fenêtre sait changer de taille quand on change le réglage (facultatif)
type ScaleHost interface {
	ApplyUIScale()
}

func (u *UI) setUIScale(v int) {
	if u.cfg.UIScale == v {
		return
	}
	u.cfg.UIScale = v
	u.dirty = true
	if h, ok := u.host.(ScaleHost); ok {
		h.ApplyUIScale()
	}
	if u.Plugin {
		u.Toast(T("La nouvelle taille s'appliquera à la prochaine ouverture du plugin"))
	}
	u.host.Invalidate()
}
