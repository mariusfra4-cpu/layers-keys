package main

import "testing"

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
