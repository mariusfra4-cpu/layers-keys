package main

import "testing"

// un clavier à plusieurs ports envoie « volume 0 » sur des canaux qui ne jouent pas : le son ne doit pas se couper
func TestMidiVolumeCanauxMuets(t *testing.T) {
	u, _, e := newTestUI(t, "")
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
	// au démarrage, la workstation envoie CC7 = 0 et CC11 = 0 sur les canaux 2 à 16
	for ch := 1; ch < 16; ch++ {
		u.MidiFast(uint32(0xB0|ch) | 7<<8 | 0<<16)
		u.MidiFast(uint32(0xB0|ch) | 11<<8 | 0<<16)
	}
	if g := e.cc7 * e.cc11; g < 0.99 {
		t.Fatalf("volume coupé par des canaux qui ne jouent pas : %.2f", g)
	}
	// on joue sur le canal 1 : le son sort
	u.MidiFast(0x90 | 60<<8 | 100<<16)
	l := make([]int16, 2*1024)
	peak := 0
	for k := 0; k < 8; k++ {
		e.Render(l)
		for _, v := range l {
			if int(v) > peak {
				peak = int(v)
			}
		}
	}
	if peak < 500 {
		t.Fatalf("aucun son en jouant sur le canal 1 (crête %d)", peak)
	}
	// le canal 1 lui-même baisse son volume : c'est voulu, on le suit
	u.MidiFast(0xB0 | 7<<8 | 0<<16)
	if g := e.cc7 * e.cc11; g > 0.01 {
		t.Fatalf("CC7 = 0 sur le canal qui joue devrait couper (gain %.2f)", g)
	}
	u.MidiFast(0xB0 | 7<<8 | 127<<16)
	// pédale d'expression sur le canal qui joue : suivie
	u.MidiFast(0xB0 | 11<<8 | 64<<16)
	if g := e.cc7 * e.cc11; g < 0.45 || g > 0.55 {
		t.Fatalf("expression à mi-course attendue ≈ 0.5, obtenu %.2f", g)
	}
	// une deuxième couche joue sur le canal 2 (volume 0 reçu avant) : le canal 1 reste le plus fort
	u.MidiFast(0x91 | 64<<8 | 100<<16)
	if g := e.cc7 * e.cc11; g < 0.45 {
		t.Fatalf("le canal 2 muet ne doit pas couper le canal 1 (gain %.2f)", g)
	}
}
