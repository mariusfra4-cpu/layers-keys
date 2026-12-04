package main

import "testing"

func TestTailleInterface(t *testing.T) {
	cas := []struct {
		choice    int
		dpi, w, h float64
		want      float64
		pourquoi  string
	}{
		{0, 1, 1920 - 24, 1040 - 56, 1.32, "Auto sur 1920×1080 : remplit l'écran"},
		{0, 1, 2560 - 24, 1400 - 56, 1.5, "Auto sur grand écran : 150 % au plus"},
		{0, 1, 1366 - 24, 728 - 56, 0.9, "petit portable : réduit pour tenir"},
		{100, 1, 1896, 984, 1, "100 %"},
		{125, 1, 1896, 984, 1.25, "125 %"},
		{150, 1, 1896, 984, 1.32, "150 % trop grand : limité à l'écran"},
		{100, 1.5, 2880, 1650, 1.5, "Windows à 150 % : net et à la bonne taille"},
		{0, 1, 0, 0, 1, "écran inconnu"},
	}
	for _, c := range cas {
		if got := pickUIScale(c.choice, c.dpi, c.w, c.h); got != c.want {
			t.Errorf("%s : %.2f, attendu %.2f", c.pourquoi, got, c.want)
		}
	}
	for _, s := range []float64{0.9, 1, 1.25, 1.33, 1.37, 1.5} {
		if got := fitIn(float64(scaledSize(WinW, s)), float64(scaledSize(WinH, s))); got != s {
			t.Errorf("fenêtre à %.2f relue à %.2f", s, got)
		}
	}
}

// à toutes les tailles, un clic tombe sur le même bouton (la disposition ne bouge pas)
func TestTailleInterfaceDessin(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	for _, s := range []float64{1, 1.25, 1.5} {
		c := NewCanvasScaled(WinW, WinH, s)
		u.Draw(c)
		if c.PW != scaledSize(WinW, s) || len(c.Pix) != c.PW*c.PH {
			t.Fatalf("échelle %.2f : image %dx%d", s, c.PW, c.PH)
		}
		if r := u.find("stopall"); r == nil || r.r.x != 1064 {
			t.Fatalf("échelle %.2f : les zones cliquables doivent rester en coordonnées de l'interface", s)
		}
	}
}
