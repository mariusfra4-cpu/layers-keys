package main

import (
	"os"
	"testing"
)

// captures du guide d'utilisation, en français et en anglais (GUIDESHOTS=dossier)
func TestGuideShots(t *testing.T) {
	dir := os.Getenv("GUIDESHOTS")
	if dir == "" {
		t.Skip()
	}
	defer SetLang(langFR)
	for _, l := range []struct {
		lang int
		code string
	}{{langFR, "fr"}, {langEN, "en"}} {
		u, _, e := newTestUI(t, "")
		u.cfg.Lang = l.code
		SetLang(l.lang)
		u.setNotation()
		u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
		u.loadSource(1, SrcCfg{Kind: "builtin", Builtin: iPad})
		u.loadSource(2, SrcCfg{Kind: "builtin", Builtin: iLead})
		u.loadSource(3, SrcCfg{Kind: "builtin", Builtin: iBass})
		u.labels[0], u.labels[1], u.labels[2], u.labels[3] = "Grand Piano", "Worship Pad", "Lead", "Bass"
		e.ch[0].Vol, e.ch[1].Vol, e.ch[2].Vol, e.ch[3].Vol = 0, -6, -10, -4
		u.cfg.Presets[0].Name, u.cfg.Presets[1].Name = "Louange", "Adoration"
		if l.lang == langEN {
			u.cfg.Presets[0].Name, u.cfg.Presets[1].Name = "Praise", "Worship"
		}
		for _, n := range []int{53, 57, 60, 64} {
			u.counts[n] = 1
		}
		u.sel = 0
		shotPNG(t, dir, l.code+"_principal", u)
		for _, n := range []int{53, 57, 60, 64} {
			u.counts[n] = 0
		}
		// split : la basse à gauche, le piano à droite
		u.cycleZone(3)
		u.cycleZone(0)
		u.cycleZone(0)
		u.toast = ""
		u.sel = 3
		for _, n := range []int{41, 65, 69, 72} {
			u.counts[n] = 1
		}
		shotPNG(t, dir, l.code+"_split", u)
		for n := range u.counts {
			u.counts[n] = 0
		}
		u.setZone(0, zoneAll)
		u.setZone(3, zoneAll)
		// molette sur le lead sélectionné
		u.sel = 2
		u.Tick()
		e.Control(1, 90)
		u.Tick()
		shotPNG(t, dir, l.code+"_lead_selectionne", u)
		u.OpenWheel()
		shotPNG(t, dir, l.code+"_molette", u)
		u.closeOverlay()
		e.Control(1, 0)
		// pad sélectionné : la molette ouvre le son (réglé tout seul)
		u.sel = 1
		u.Tick()
		shotPNG(t, dir, l.code+"_pad", u)
		// orgue : le Leslie s'allume tout seul, la molette règle sa vitesse
		u.loadSource(4, SrcCfg{Kind: "builtin", Builtin: iSquare})
		u.srcCfg[4] = SrcCfg{Kind: "sf2", Name: "Hammond B3", File: "/sons/Hammond B3.sf2"}
		u.labels[4] = "Hammond B3"
		u.setIcon(4, soundIcon("Hammond B3", "/sons/Hammond B3.sf2", true, 0, 0))
		u.autoSync()
		u.sel = 4
		u.Tick()
		shotPNG(t, dir, l.code+"_leslie", u)
		u.sel = 0
		// bibliothèque de sons
		var ss []LibSound
		for _, n := range []string{"Concert Grand", "Yamaha C7", "Rhodes Suitcase", "DX7 E.Piano", "Hammond B3", "Full Percussion", "Saw Lead", "Square Lead", "Supersaw", "Juno Pluck", "Warm Pad", "Worship Pad", "Strings Ensemble", "Finger Bass", "Drum Kit"} {
			ss = append(ss, LibSound{Name: n, File: "/sons/" + n + ".wav", Kind: "audio", Cat: libCat(n, "", false, 0, 0, 1, nil)})
		}
		sortLib(ss)
		u.libs.mu.Lock()
		u.libs.lib = &Library{Version: libVersion, Dir: "/Users/Moi/Music/Sons", Sounds: ss, Pads: defaultPadCfg()}
		u.libs.mu.Unlock()
		u.openSoundMenu(0)
		shotPNG(t, dir, l.code+"_bibliotheque", u)
		// favoris : 4 sons étoilés, la rangée ★ FAVORIS en premier
		u.libs.mu.Lock()
		for _, s := range ss {
			switch s.Name {
			case "Yamaha C7", "Rhodes Suitcase", "Worship Pad", "Hammond B3":
				u.libs.lib.Favs = append(u.libs.lib.Favs, s.favKey())
			}
		}
		u.libs.mu.Unlock()
		shotPNG(t, dir, l.code+"_favoris", u)
		u.libs.mu.Lock()
		u.libs.lib.Favs = nil
		u.libs.mu.Unlock()
		u.closeOverlay()
		u.OpenFXWin()
		shotPNG(t, dir, l.code+"_effets", u)
		u.OpenEQ()
		shotPNG(t, dir, l.code+"_egaliseur", u)
		u.SetMidiDevs([]string{"Yamaha PSR-SX900", "Arturia KeyLab 61"}, nil)
		u.MidiFrom(0, 0x90|60<<8|96<<16)
		u.MidiFast(0x80 | 60<<8)
		u.midiTick()
		u.OpenSettings()
		shotPNG(t, dir, l.code+"_parametres", u)
		u.openAudioMenu()
		shotPNG(t, dir, l.code+"_audio", u)
		look.tab = 0
		u.OpenLook()
		shotPNG(t, dir, l.code+"_personnaliser", u)
		look.tab = 1
		shotPNG(t, dir, l.code+"_ecritures", u)
		look.tab = 0
		u.closeOverlay()
		u.licShow = true
		shotPNG(t, dir, l.code+"_licence", u)
		u.licShow = false
		u.Plugin = true
		u.PluginInfo = func() (int, bool, int) { return 24, true, 0 }
		u.OnShowLog = func() {}
		shotPNG(t, dir, l.code+"_plugin", u)
		u.Plugin = false
		// HOLD verrouillé sur le pad : l'accord Fa Maj7 reste, la piste est fermée aux nouvelles notes
		u.closeOverlay()
		e.SetHold(1, true)
		for k, n := range []int{53, 57, 60, 64} {
			e.NoteOn(n, 100, 500+k)
		}
		for k := range []int{53, 57, 60, 64} {
			e.NoteOff(500 + k)
		}
		u.sel = 1
		u.Tick()
		shotPNG(t, dir, l.code+"_hold", u)
		e.SetHold(1, false)
		e.Panic()
		// clic droit sur le volume de la piste 2 : petit menu, puis choix du CC
		drawUI(u)
		r := u.find("vol1").r
		mx, my := r.x+r.w*3/4, r.y+r.h/2
		u.MouseMove(mx, my, false)
		u.RightDown(mx, my)
		shotPNG(t, dir, l.code+"_clic_droit", u)
		u.openCCChooser("vol1", mx, my)
		u.MouseMove(mx+60, my+20+2*30+10, false)
		shotPNG(t, dir, l.code+"_choisir_cc", u)
		u.closeOverlay()
		u.learnSet("vol1", 7)
		u.learnSet("pan0", 21)
		u.toast = ""
		u.MouseMove(1190, 780, false)
		shotPNG(t, dir, l.code+"_cc_associe", u)
		u.learnClear()
	}
}
