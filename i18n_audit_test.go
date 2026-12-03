package main

import (
	"fmt"
	"os"
	"sort"
	"strings"
	"testing"
	"unicode"
)

// fait passer le logiciel par tous ses écrans en anglais puis en espagnol et liste les textes restés en français
func auditScreens(t *testing.T, lang int) map[string]bool {
	miss := map[string]bool{}
	trMiss = func(fr string) { miss[fr] = true }
	defer func() { trMiss = nil }()
	u, _, _ := newTestUI(t, "")
	SetLang(lang) // après le démarrage : le logiciel règle la langue d'après ses réglages
	defer SetLang(langFR)
	u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
	var ss []LibSound
	for _, n := range []string{"Concert Grand", "Rhodes", "Hammond B3", "Saw Lead", "Warm Pad", "Strings", "Finger Bass", "Drum Kit", "Nylon Guitar", "Choir", "Glockenspiel", "Alto Sax", "Supersaw", "Zorglub"} {
		ss = append(ss, LibSound{Name: n, File: "/sons/" + n + ".wav", Kind: "audio", Cat: libCat(n, "", false, 0, 0, 1, nil)})
	}
	u.libs.mu.Lock()
	u.libs.lib = &Library{Version: libVersion, Dir: "/sons", Sounds: ss, Pads: defaultPadCfg()}
	u.libs.mu.Unlock()
	cv := NewCanvas(WinW, WinH)
	draw := func() {
		u.Draw(cv)
		cv.Texts = cv.Texts[:0]
	}
	for _, plugin := range []bool{false, true} {
		u.Plugin = plugin
		if plugin {
			u.PluginInfo = func() (int, bool, int) { return 3, true, 0 }
			u.OnShowLog = func() {}
		}
		draw()
		screens := []func(){
			u.OpenSettings, u.openAudioMenu, u.openAPIMenu, u.openDeviceMenu, u.openRateMenu, u.openBufferMenu,
			u.OpenVelocity, u.OpenWheel, u.OpenEQ, u.OpenFXWin, u.OpenProjectMenu, func() { u.openSoundMenu(0) },
			func() { look.tab = 0; u.OpenLook() }, func() { look.tab = 1; u.OpenLook() }, func() { look.tab = 2; u.OpenLook() },
			u.openLearnList, func() { u.openRename(0) }, func() { u.openRenameTrack(1) },
		}
		for _, open := range screens {
			open()
			draw()
			if u.ov != nil && u.ov.items != nil {
				for _, it := range u.ov.items {
					T(it.text)
					T(it.sub)
				}
			}
			u.closeOverlay()
		}
		// panneau de chaque piste, molette, bouton LESLIE, etc.
		for i := 0; i < nCh; i++ {
			u.sel = i
			draw()
		}
		u.licShow = true
		draw()
		u.licShow = false
	}
	return miss
}

var trValues map[string]bool

func frenchLooking(s string) bool {
	if trValues == nil {
		trValues = map[string]bool{}
		for _, v := range trTable {
			trValues[v[0]] = true
			trValues[v[1]] = true
		}
		for _, v := range ptTable {
			trValues[v] = true
		}
	}
	t := strings.TrimSpace(s)
	if trValues[s] || trValues[t] {
		return false // déjà une traduction, repassée au traducteur
	}
	letters := 0
	for _, r := range s {
		if unicode.IsLetter(r) {
			letters++
		}
	}
	if letters < 3 {
		return false
	}
	// chiffres et unités seuls (« 120 Hz », « +0.0 dB », « 4.8 Hz », « 10 ms »…)
	digits := 0
	for _, r := range t {
		if unicode.IsDigit(r) {
			digits++
		}
	}
	w := strings.Fields(strings.NewReplacer("Hz", "", "kHz", "", "dB", "", "ms", "", "%", "", "samples", "", "sons", "").Replace(t))
	if digits > 0 && len(w) <= 1 {
		return false
	}
	low := strings.ToLower(s)
	// noms de sons, de notes, de marques : pas à traduire
	for _, skip := range []string{"grand piano", "layers keys", "jb praise", "concert grand", "rhodes", "hammond", "saw lead", "warm pad", "finger bass", "drum kit", "nylon guitar", "glockenspiel", "alto sax", "supersaw", "zorglub", "strings", "choir", "coreaudio", "wasapi", "asio", "mme"} {
		if strings.Contains(low, skip) && len(s) < 40 {
			return false
		}
	}
	return true
}

func TestI18nNothingLeftInFrench(t *testing.T) {
	for _, lang := range []int{langEN, langES, langPT} {
		miss := auditScreens(t, lang)
		var list []string
		for s := range miss {
			if frenchLooking(s) {
				list = append(list, s)
			}
		}
		sort.Strings(list)
		name := map[int]string{langEN: "anglais", langES: "espagnol", langPT: "portugais"}[lang]
		if os.Getenv("I18NLIST") != "" {
			for _, s := range list {
				fmt.Printf("%s\t%q\n", name, s)
			}
		}
		// garde-fou permanent : aucun texte avec des mots ou des accents typiquement français
		frWords := []string{" le ", " la ", " les ", " des ", " du ", " une ", " pour ", " sur ", " avec ", " dans ", " est ", " tout ", "é", "è", "à", "ç", "ê", "û", "ô", "œ"}
		for _, s := range list {
			low := " " + strings.ToLower(s) + " "
			for _, w := range frWords {
				if lang == langPT && (w == "é" || w == "à" || w == "ç" || w == "ê" || w == "ô" || w == " para " || w == " des ") {
					continue // le portugais a aussi ces lettres
				}
				if lang == langES && (w == "é" || w == " la " || w == " des " || w == " tout ") {
					continue // l'espagnol a aussi ces lettres et mots
				}
				if strings.Contains(low, w) && !strings.Contains(low, "français") && !strings.Contains(low, "español") && !strings.Contains(low, "português") && !strings.Contains(low, "eléc") {
					t.Errorf("en %s, texte resté en français : %q", name, s)
					break
				}
			}
		}
	}
}

// photos du logiciel en anglais et en espagnol (LANGSHOTS=dossier)
func TestLangShots(t *testing.T) {
	dir := os.Getenv("LANGSHOTS")
	if dir == "" {
		t.Skip()
	}
	for _, l := range []struct {
		lang int
		code string
	}{{langEN, "en"}, {langES, "es"}} {
		u, _, _ := newTestUI(t, "")
		u.cfg.Lang = l.code
		SetLang(l.lang)
		u.setNotation()
		u.loadSource(0, SrcCfg{Kind: "builtin", Builtin: iGrand})
		u.loadSource(1, SrcCfg{Kind: "builtin", Builtin: iPad})
		for _, n := range []int{53, 57, 60, 64} {
			u.counts[n] = 1
		}
		shotPNG(t, dir, l.code+"_1_principal", u)
		for _, n := range []int{53, 57, 60, 64} {
			u.counts[n] = 0
		}
		u.OpenSettings()
		shotPNG(t, dir, l.code+"_2_parametres", u)
		u.OpenFXWin()
		shotPNG(t, dir, l.code+"_3_effets", u)
		u.licShow = true
		shotPNG(t, dir, l.code+"_4_licence", u)
		u.licShow = false
		look.tab = 0
		u.OpenLook()
		shotPNG(t, dir, l.code+"_5_personnaliser", u)
		u.closeOverlay()
	}
	SetLang(langFR)
}

// chaque texte traduit en anglais/espagnol l'est aussi en portugais
func TestI18nPortugaisComplet(t *testing.T) {
	for k := range trTable {
		if ptTable[k] == "" {
			t.Errorf("sans portugais : %q", k)
		}
	}
	for k := range ptTable {
		if _, ok := trTable[k]; !ok {
			t.Errorf("portugais en trop : %q", k)
		}
	}
}
