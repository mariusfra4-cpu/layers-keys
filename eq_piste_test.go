package main

import "testing"

// EQ réglé sur la piste 1, puis on touche un réglage de la piste 2 (pan, volume, M/S/H…) et on ouvre l'EQ :
// c'est celui de la piste 2 qui doit s'ouvrir, sans les réglages de la piste 1.
func TestEQSuitLaPisteTouchee(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
	u.loadSource(1, SrcCfg{Kind: "builtin", Builtin: 2})
	waitLoaded(t, u, 0)
	waitLoaded(t, u, 1)
	clickID(t, u, "name0")
	clickID(t, u, "btnEQ")
	clickID(t, u, "eqOn")
	u.closeOverlay()
	drawUI(u)
	for _, id := range []string{"pan1", "mute1", "solo1", "hold1"} {
		u.sel = 0
		drawUI(u)
		r := u.find(id)
		if r == nil {
			continue
		}
		if r.row != 2 {
			t.Fatalf("%s n'est pas rattaché à la piste 2", id)
		}
		x, y := centre(r.r)
		u.MouseDown(x, y)
		u.MouseUp(x, y)
		if u.sel != 1 {
			t.Fatalf("clic sur %s : la piste 2 devrait être sélectionnée (sel=%d)", id, u.sel)
		}
	}
	u.sel = 0
	drawUI(u)
	r := u.find("pan1")
	x, y := centre(r.r)
	u.MouseDown(x, y)
	u.MouseUp(x, y)
	clickID(t, u, "btnEQ")
	if u.fxTr != 1 || u.fx().EQ.On {
		t.Fatalf("l'EQ ouvert devrait être celui de la piste 2, éteint (piste %d, allumé=%v)", u.fxTr+1, u.fx().EQ.On)
	}
	if !u.fxAt(0).EQ.On {
		t.Fatal("l'EQ de la piste 1 a été perdu")
	}
}
