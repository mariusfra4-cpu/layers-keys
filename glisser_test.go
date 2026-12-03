package main

import (
	"path/filepath"
	"testing"
)

// glisser un son vers une autre rangée : il y reste (enregistré, relu par le plugin, gardé après une nouvelle analyse)
func TestGlisserSon(t *testing.T) {
	dir := t.TempDir()
	cfg := filepath.Join(dir, "config.json")
	u, _, _ := newTestUI(t, cfg)
	if err := saveLibrary(libraryPath(cfg), favLib()); err != nil {
		t.Fatal(err)
	}
	u.libLoad()
	u.openSoundMenu(0)
	drawUI(u)
	src := u.find("lib1_0") // « Rhodes Suitcase », rangée PIANO ÉLEC.
	if src == nil {
		t.Fatal("pas de son dans la rangée 1")
	}
	var dst rect
	for _, d := range u.libs.drops {
		if d.k == catOrgan {
			dst = d.r
		}
	}
	if dst.w == 0 {
		t.Fatal("rangée ORGUE introuvable")
	}
	x, y := centre(src.r)
	tx, ty := centre(dst)
	u.MouseMove(x, y, false)
	u.MouseDown(x, y)
	u.MouseMove(x+20, y+5, true)
	u.MouseMove(tx, ty, true)
	drawUI(u) // le nom suit la souris pendant le glisser
	u.MouseUp(tx, ty)
	if u.srcCfg[0].Kind != "" || u.ov == nil {
		t.Fatal("glisser ne doit pas charger le son")
	}
	cats := u.library().byCat()
	if len(cats[catEPiano]) != 0 || len(cats[catOrgan]) != 2 {
		t.Fatalf("pas déplacé : ep=%d orgue=%d", len(cats[catEPiano]), len(cats[catOrgan]))
	}
	waitFor(t, func() bool { return len(loadLibrary(libraryPath(cfg)).Moves) == 1 })
	// le plugin voit la même chose
	p, _, _ := newTestUI(t, cfg)
	p.Plugin = true
	p.libLoad()
	if c := p.library().byCat(); len(c[catOrgan]) != 2 {
		t.Fatal("plugin : pas déplacé")
	}
	// une nouvelle analyse recalcule les familles, le choix fait à la main reste
	l := loadLibrary(libraryPath(cfg))
	l.relabel()
	if c := l.byCat(); len(c[catOrgan]) != 2 {
		t.Fatal("perdu après une nouvelle analyse")
	}
	// un simple clic charge toujours le son
	drawUI(u)
	r := u.find("lib0_0")
	x, y = centre(rect{r.r.x, r.r.y, r.r.w - 40, r.r.h})
	u.MouseMove(x, y, false)
	u.MouseDown(x, y)
	u.MouseUp(x, y)
	if u.srcCfg[0].Kind == "" {
		t.Fatal("le clic ne charge plus le son")
	}
}
