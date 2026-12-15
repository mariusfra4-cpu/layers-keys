package main

import "testing"

// chaque preset garde l'EQ et les effets de ses pistes : l'EQ du piano (preset 1) ne passe pas sur le pad (preset 2)
func TestPresetGardeEQParPiste(t *testing.T) {
	u, _, e := newTestUI(t, "")
	u.applyPreset(0)
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
	waitLoaded(t, u, 0)
	u.fxSetAt(0, func(c *FXCfg) { c.EQ.On = true; c.EQ.P1.G = 9 })
	u.savePreset()

	// preset 2 jamais enregistré : la piste 1 ne reprend pas l'EQ du piano
	u.applyPreset(1)
	if u.fxAt(0).EQ.On || e.FX(0).EQ.On {
		t.Fatal("preset 2 vide : la piste 1 a gardé l'EQ du preset 1")
	}
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: 2})
	waitLoaded(t, u, 0)
	u.fxSetAt(0, func(c *FXCfg) { c.Chorus.On = true })
	u.savePreset()

	// retour au preset 1 : son EQ revient, sans le chorus du preset 2
	u.applyPreset(0)
	if f := u.fxAt(0); !f.EQ.On || f.EQ.P1.G != 9 || f.Chorus.On {
		t.Fatalf("preset 1 : EQ attendu sans chorus, obtenu EQ=%v gain=%.1f chorus=%v", f.EQ.On, f.EQ.P1.G, f.Chorus.On)
	}
	if f := e.FX(0); !f.EQ.On || f.Chorus.On {
		t.Fatal("preset 1 : le moteur n'a pas reçu les bons effets")
	}
	u.applyPreset(1)
	if f := u.fxAt(0); f.EQ.On || !f.Chorus.On {
		t.Fatalf("preset 2 : chorus attendu sans EQ, obtenu EQ=%v chorus=%v", f.EQ.On, f.Chorus.On)
	}
	// les autres pistes ne sont pas touchées
	for i := 1; i < nCh; i++ {
		if f := u.fxAt(i); f.EQ.On || f.Chorus.On {
			t.Fatalf("piste %d : effets inattendus", i+1)
		}
	}
}
