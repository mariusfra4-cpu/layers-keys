package main

// Volume des pistes « à midi » : 0 dB au milieu du curseur, +10 dB tout à droite,
// une courbe douce vers la gauche (jusqu'au silence, -60 dB).

import "math"

const volMax = 10.0

func volToPos(db float64) float64 {
	if db >= 0 {
		return clamp01(0.5 + db/(2*volMax))
	}
	return 0.5 - 0.5*math.Sqrt(math.Min(1, -db/60))
}

func posToVol(p float64) float64 {
	p = clamp01(p)
	var db float64
	if p >= 0.5 {
		db = (p - 0.5) * 2 * volMax
	} else {
		q := (0.5 - p) / 0.5
		db = -60 * q * q
	}
	return math.Round(db*2) / 2
}
