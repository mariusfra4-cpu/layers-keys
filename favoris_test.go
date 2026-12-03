package main

import (
	"path/filepath"
	"testing"
	"time"
)

func favLib() *Library {
	var ss []LibSound
	for _, n := range []string{"Concert Grand", "Yamaha C7", "Rhodes Suitcase", "Hammond B3", "Warm Pad", "Worship Pad"} {
		ss = append(ss, LibSound{Name: n, File: "/sons/" + n + ".wav", Kind: "audio", Cat: libCat(n, "", false, 0, 0, 1, nil)})
	}
	ss = append(ss, LibSound{Name: "Strings", File: "/sons/gm.sf2", Kind: "sf2", Bank: 0, Prog: 48, Cat: catStrings},
		LibSound{Name: "Choir", File: "/sons/gm.sf2", Kind: "sf2", Bank: 0, Prog: 52, Cat: catChoir})
	sortLib(ss)
	return &Library{Version: libVersion, Dir: "/sons", Sounds: ss, Pads: defaultPadCfg()}
}

// ★ : favori gardé, partagé entre le logiciel et le plugin, rangée FAVORIS en premier, le clic sur l'étoile ne charge pas le son
func TestFavoris(t *testing.T) {
	dir := t.TempDir()
	cfg := filepath.Join(dir, "config.json")
	u, _, _ := newTestUI(t, cfg)
	if err := saveLibrary(libraryPath(cfg), favLib()); err != nil {
		t.Fatal(err)
	}
	u.libLoad()
	u.openSoundMenu(0)
	drawUI(u)
	if u.find("libstar-1_0") != nil {
		t.Fatal("rangée des favoris visible sans favori")
	}
	// étoile du deuxième son de la rangée PIANO
	var star *region
	for i := range u.regions {
		if u.regions[i].id == "libstar0_1" {
			r := u.regions[i]
			star = &r
		}
	}
	if star == nil {
		t.Fatal("pas d'étoile")
	}
	x, y := centre(star.r)
	u.MouseMove(x, y, false)
	u.MouseDown(x, y)
	u.MouseUp(x, y)
	if u.srcCfg[0].Kind != "" || u.ov == nil {
		t.Fatal("le clic sur l'étoile a chargé le son")
	}
	lib := u.library()
	if len(lib.Favs) != 1 {
		t.Fatalf("favoris : %v", lib.Favs)
	}
	// SF2 : deux sons du même fichier restent distincts
	for _, s := range lib.Sounds {
		if s.Name == "Choir" {
			u.libToggleFav(s)
		}
	}
	drawUI(u)
	if u.find("libstar-1_0") == nil || u.find("libstar-1_1") == nil || u.find("libstar-1_2") != nil {
		t.Fatal("rangée FAVORIS : 2 sons attendus")
	}
	// enregistré (en arrière-plan) puis relu par une autre fenêtre (le plugin dans le DAW)
	waitFor(t, func() bool { return len(loadLibrary(libraryPath(cfg)).Favs) == 2 })
	p, _, _ := newTestUI(t, cfg)
	p.Plugin = true
	p.libLoad()
	if got := p.library().favSet(); len(got) != 2 {
		t.Fatalf("plugin : %v", got)
	}
	// le plugin enlève un favori : le logiciel le voit à la prochaine ouverture
	for _, s := range p.library().Sounds {
		if s.Name == "Choir" {
			p.libToggleFav(s)
		}
	}
	waitFor(t, func() bool { return len(loadLibrary(libraryPath(cfg)).Favs) == 1 })
	u.libs.mu.Lock()
	u.libs.mod = u.libs.mod.Add(-1e9)
	u.libs.mu.Unlock()
	u.openSoundMenu(0)
	if len(u.library().Favs) != 1 {
		t.Fatalf("logiciel : %v", u.library().Favs)
	}
	// un clic sur un favori charge le son
	drawUI(u)
	r := u.find("lib-1_0")
	x, y = centre(rect{r.r.x, r.r.y, r.r.w - 40, r.r.h})
	u.MouseMove(x, y, false)
	u.MouseDown(x, y)
	u.MouseUp(x, y)
	if u.srcCfg[0].Kind == "" {
		t.Fatal("le favori ne se charge pas")
	}
}

func waitFor(t *testing.T, ok func() bool) {
	t.Helper()
	for i := 0; i < 200; i++ {
		if ok() {
			return
		}
		time.Sleep(10 * time.Millisecond)
	}
	t.Fatal("délai dépassé")
}
