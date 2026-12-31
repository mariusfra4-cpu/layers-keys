package main

import (
	"fmt"
	"testing"
)

// le bouton TOUT ARRÊTER coupe les notes tenues, la pédale et le HOLD ; il n'y a plus de « Sous… »
func TestToutArreter(t *testing.T) {
	u, _, e := newTestUI(t, "")
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
	e.SetSustain(true)
	u.KeyDown(0x5A, 0x2C, false, false)
	u.KeyUp(0x5A, 0x2C)
	if e.VoiceCount() == 0 {
		t.Fatal("la note doit sonner (pédale)")
	}
	clickID(t, u, "stopall")
	if e.VoiceCount() != 0 || e.sustain {
		t.Fatalf("TOUT ARRÊTER : %d voix, pédale %v", e.VoiceCount(), e.sustain)
	}
	drawUI(u)
	if u.find("psaveas") != nil || u.find("savepreset") != nil {
		t.Fatal("« Sous… » et l'ancien bouton Enregistrer des presets doivent avoir disparu")
	}
}

// fenêtre des Paramètres : chaque onglet s'affiche, les flèches changent d'onglet, Échap ferme
func TestParametresOnglets(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	u.OpenSettings()
	for _, tab := range u.setTabs() {
		clickID(t, u, fmt.Sprintf("settab%d", tab))
		if u.setTab != tab || u.ov == nil || !u.ov.settings {
			t.Fatalf("onglet %d", tab)
		}
	}
	u.setTab = setTabLook
	clickID(t, u, "setsize2") // 125 %
	if u.cfg.UIScale != 125 {
		t.Fatalf("taille de l'interface : %d", u.cfg.UIScale)
	}
	clickID(t, u, "setth4")
	if look.theme != 4 {
		t.Fatal("thème non choisi")
	}
	u.setLook(func(c *Config) { c.LookTheme = 0 })
	u.setTab = setTabJeu
	clickID(t, u, "setat1")
	if u.cfg.ATMode != 1 {
		t.Fatal("aftertouch")
	}
	u.overlayKey(vkDown)
	if u.setTab != setTabLangue {
		t.Fatalf("flèche bas : onglet %d", u.setTab)
	}
	u.KeyDown(vkEscape, 0, false, false)
	if u.ov != nil {
		t.Fatal("Échap doit fermer les Paramètres")
	}
	// le plugin n'a pas d'onglet Audio
	u.Plugin = true
	u.OpenSettings()
	if u.setTabs()[0] == setTabAudio {
		t.Fatal("pas d'onglet Audio dans le plugin")
	}
	drawUI(u)
}

// les réglages enregistrés avec l'ancienne liste de 19 thèmes retrouvent le bon thème
func TestAncienTheme(t *testing.T) {
	// JB Layer (version 3 des thèmes) : tout passe une fois au thème Platine
	for old := range map[int]int{0: 0, 3: 0, 8: 1, 12: 2, 16: 3, 17: 4, 18: 5, 14: 0} {
		want := thPlatine
		c := Config{LookTheme: old}
		c.sanitizeLook()
		if c.LookTheme != want || c.LookThV != 3 {
			t.Fatalf("ancien %d → %d (voulu %d)", old, c.LookTheme, want)
		}
		c.sanitizeLook() // une seconde fois : ne bouge plus
		if c.LookTheme != want {
			t.Fatalf("ancien %d : re-converti en %d", old, c.LookTheme)
		}
	}
}
