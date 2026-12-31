package main

// Fenêtre « Paramètres » : onglets à gauche (Audio, Sons, Jeu au clavier, Langue, Apparence, MIDI · Remote),
// une ligne par réglage, choix en boutons segmentés, fenêtre en verre (l'interface floutée derrière).

import (
	"fmt"
	"math"
	"path/filepath"
	"unicode/utf8"
)

const (
	setTabAudio = iota
	setTabSons
	setTabJeu
	setTabLangue
	setTabLook
	setTabMidi
	nSetTabs
)

var setTabNames = [nSetTabs]string{"Audio", "Sons", "Jeu au clavier", "Langue", "Apparence", "MIDI · Remote"}

// position de la fenêtre (interface 1200×744)
var setWin = rect{120, 58, 960, 620}

// bas de la zone des réglages (au-dessus du pied de la fenêtre)
func setContentBottom() int { return setWin.y + setWin.h - setFootH - 10 }

const (
	setSideW = 210
	setHeadH = 58
	setFootH = 40
	setRowH  = 54
)

// onglets affichés (le plugin n'a pas de réglages audio : c'est le logiciel hôte qui gère le son)
func (u *UI) setTabs() []int {
	var t []int
	for i := 0; i < nSetTabs; i++ {
		if i == setTabAudio && u.Plugin {
			continue
		}
		t = append(t, i)
	}
	return t
}

// OpenSettings ouvre la fenêtre des Paramètres sur le dernier onglet utilisé
func (u *UI) OpenSettings() {
	u.libRefresh()
	ok := false
	for _, t := range u.setTabs() {
		ok = ok || t == u.setTab
	}
	if !ok {
		u.setTab = u.setTabs()[0]
	}
	u.ov = &overlay{title: T("Paramètres"), settings: true, sel: -1, live: true,
		hint: T("Échap pour fermer · les changements sont enregistrés tout seuls")}
	u.host.Invalidate()
}

// texte : largeur approximative (pour placer les boutons à droite)
func approxTextW(s string, font int) int {
	per := map[int]float64{fontXs: 6.2, fontSm: 6.8, fontMd: 7.2, fontMdB: 7.8, fontLg: 9.4}[font]
	if per == 0 {
		per = 7
	}
	return int(math.Ceil(float64(utf8.RuneCountInString(s)) * per))
}

// ---------------------------------------------------------------- petits éléments

type setRow struct {
	rowH int // hauteur des lignes (0 = setRowH)
	u    *UI
	c    *Canvas
	x, w int // zone du contenu
	y    int // haut de la prochaine ligne
}

func (s *setRow) section(t string) {
	s.y += 8
	s.c.Text(s.x, s.y, s.w, 16, T(t), fontXs, colGold, 0)
	s.y += 24
}

// row : une ligne (titre + petite explication) ; renvoie le centre vertical pour le réglage à droite
func (s *setRow) row(label, sub string) int {
	c := s.c
	h := s.rowH
	if h == 0 {
		h = setRowH
	}
	d := (setRowH - h) / 2
	if sub != "" {
		c.Text(s.x, s.y+9-d, s.w-300, 20, T(label), fontMdB, colText, 0)
		c.Text(s.x, s.y+29-d, s.w-300, 14, T(sub), fontXs, colText2, 0)
	} else {
		c.Text(s.x, s.y, s.w-300, h, T(label), fontMdB, colText, 0)
	}
	c.Rect(s.x, s.y+h-1, s.w, 1, colLine, 0.8)
	cy := s.y + h/2
	s.y += h
	return cy
}

// seg : boutons segmentés alignés à droite ; renvoie le bord gauche
func (s *setRow) seg(id string, cy int, opts []string, cur int, pick func(i int)) int {
	u, c := s.u, s.c
	ws := make([]int, len(opts))
	tot := 6
	for i, o := range opts {
		ws[i] = approxTextW(o, fontSm) + 26
		tot += ws[i] + 2
	}
	x := s.x + s.w - tot
	y := cy - 17
	c.RRect(float64(x), float64(y), float64(tot), 34, 9, 0x0a101a, 1)
	c.RRectStroke(float64(x), float64(y), float64(tot), 34, 9, 1, 0x26344d, 1)
	bx := x + 3
	for i, o := range opts {
		i := i
		r := rect{bx, y + 3, ws[i], 28}
		fg := uint32(0xaab5ca)
		if i == cur {
			c.RRectGrad(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 7, colGoldHi, colGold, 1)
			fg = colDark
		} else if u.hover(r) {
			c.RRect(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 7, 0x1a2538, 1)
			fg = colText
		}
		c.Text(r.x, r.y, r.w, r.h, o, fontSm, fg, 1)
		u.reg(region{r: r, id: fmt.Sprintf("%s%d", id, i), down: func(int, int) {
			pick(i)
			u.host.Invalidate()
		}})
		bx += ws[i] + 2
	}
	return x
}

// chip : une valeur sur laquelle on clique pour la changer (ouvre une liste)
func (s *setRow) chip(id string, cy, right int, text string, click func()) int {
	return s.chipT(id, cy, right, text, click, true)
}

// chipRaw : pastille avec un texte du musicien (nom de dossier) : jamais traduit
func (s *setRow) chipRaw(id string, cy, right int, text string, click func()) int {
	return s.chipT(id, cy, right, text, click, false)
}

func (s *setRow) chipT(id string, cy, right int, text string, click func(), tr bool) int {
	u, c := s.u, s.c
	shown := text
	if tr {
		shown = T(text)
	}
	w := textWidth(shown, fontSm) + 42 // largeur mesurée sur le texte affiché (traduit, taille des écritures)
	if w > 330 {
		w = 330
	}
	r := rect{right - w, cy - 16, w, 32}
	bg := uint32(0x1a2538)
	if u.hover(r) {
		bg = 0x24324b
	}
	c.RRect(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 8, bg, 1)
	c.RRectStroke(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 8, 1, 0x2b3b57, 1)
	c.TextRaw(r.x+12, r.y, r.w-34, r.h, shown, fontSm, colText, 0)
	c.Text(r.x+r.w-22, r.y, 14, r.h, "›", fontLg, colGold, 1)
	u.reg(region{r: r, id: id, down: func(int, int) { click() }})
	return r.x
}

// btn : bouton d'action (doré = action principale)
func (s *setRow) btn(id string, cy, right int, text string, gold bool, click func()) int {
	w := maxi(approxTextW(T(text), fontSm), textWidth(T(text), fontSm)) + 32
	r := rect{right - w, cy - 16, w, 32}
	if gold {
		s.u.buttonC(s.c, id, r, T(text), true, colGold, colDark, fontSm, click)
	} else {
		s.u.button(s.c, id, r, T(text), false, fontSm, click)
	}
	return r.x
}

func (s *setRow) value(cy int, text string, col uint32) {
	s.c.Text(s.x+s.w-320, cy-10, 320, 20, text, fontMdB, col, 2)
}

// ---------------------------------------------------------------- la fenêtre

func (u *UI) drawSettingsWin(c *Canvas) {
	W := setWin
	// fond : l'interface floutée et assombrie, vue à travers le verre
	glassPanel(c, W.x, W.y, W.w, W.h, 14, 0.45)
	u.reg(region{r: rect{0, 0, c.W, c.H}, id: "ovbg", down: func(int, int) { u.closeOverlay() }})
	u.reg(region{r: W, id: "ovpanel", down: func(int, int) {}})

	// en-tête
	c.Text(W.x+24, W.y, 400, setHeadH, T("Paramètres"), fontXl, colGold, 0)
	cr := rect{W.x + W.w - 46, W.y + 14, 30, 30}
	cbg := uint32(0x1a2538)
	if u.hover(cr) {
		cbg = 0x2b3850
	}
	c.RRect(float64(cr.x), float64(cr.y), 30, 30, 8, cbg, 0.9)
	c.Line(float64(cr.x+10), float64(cr.y+10), float64(cr.x+20), float64(cr.y+20), 1.8, colText2, 1)
	c.Line(float64(cr.x+20), float64(cr.y+10), float64(cr.x+10), float64(cr.y+20), 1.8, colText2, 1)
	u.reg(region{r: cr, id: "setclose", down: func(int, int) { u.closeOverlay() }})
	c.Rect(W.x, W.y+setHeadH, W.w, 1, 0x223049, 0.9)

	// onglets
	sx := W.x + 10
	ty := W.y + setHeadH + 14
	for _, t := range u.setTabs() {
		t := t
		r := rect{sx, ty, setSideW - 20, 42}
		on := t == u.setTab
		fg, ic := uint32(0xaab5ca), uint32(0x8d9ab3)
		if on {
			c.Glow(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 9, 8, colGold, 0.25)
			c.RRectGrad(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 9, colGoldHi, colGold, 1)
			fg, ic = colDark, colDark
		} else if u.hover(r) {
			c.RRect(float64(r.x), float64(r.y), float64(r.w), float64(r.h), 9, 0xffffff, 0.05)
			fg = colText
		}
		drawSetIcon(c, t, float64(r.x+23), float64(r.y+21), ic)
		c.Text(r.x+44, r.y, r.w-48, r.h, T(setTabNames[t]), fontMdB, fg, 0)
		u.reg(region{r: r, id: fmt.Sprintf("settab%d", t), down: func(int, int) { u.setTab = t; u.host.Invalidate() }})
		ty += 46
	}
	c.TextRaw(W.x+24, W.y+W.h-setFootH-34, setSideW-30, 16, appTitle+" "+buildTag[1:], fontXs, colText2, 0)
	c.Rect(W.x+setSideW, W.y+setHeadH+1, 1, W.h-setHeadH-setFootH-1, 0x223049, 0.9)

	// pied
	c.Rect(W.x, W.y+W.h-setFootH, W.w, 1, 0x223049, 0.9)
	c.Text(W.x+24, W.y+W.h-setFootH, W.w-48, setFootH, T("Échap pour fermer · les changements sont enregistrés tout seuls"), fontXs, colText2, 0)

	s := &setRow{u: u, c: c, x: W.x + setSideW + 26, w: W.w - setSideW - 52, y: W.y + setHeadH + 12}
	switch u.setTab {
	case setTabAudio:
		u.setAudioTab(s)
	case setTabSons:
		u.setSonsTab(s)
	case setTabJeu:
		u.setJeuTab(s)
	case setTabLangue:
		u.setLangTab(s)
	case setTabLook:
		u.setLookTab(s)
	case setTabMidi:
		u.setMidiTab(s)
	}
}

// icônes des onglets (traits simples)
func drawSetIcon(c *Canvas, t int, cx, cy float64, col uint32) {
	switch t {
	case setTabAudio: // barres d'égaliseur
		for i, hh := range []float64{4, 10, 16, 9, 4} {
			bx := cx - 8 + float64(i)*4
			c.Line(bx, cy-hh/2, bx, cy+hh/2, 1.8, col, 1)
		}
	case setTabSons: // dossier
		c.RRectStroke(cx-8, cy-5, 16, 12, 2, 1.6, col, 1)
		c.Line(cx-8, cy-5, cx-5, cy-8, 1.6, col, 1)
		c.Line(cx-5, cy-8, cx-1, cy-8, 1.6, col, 1)
	case setTabJeu: // petit clavier
		c.RRectStroke(cx-9, cy-6, 18, 12, 2, 1.6, col, 1)
		for _, k := range []float64{-4, 0, 4} {
			c.Line(cx+k, cy-6, cx+k, cy+1, 1.6, col, 1)
		}
	case setTabLangue: // globe
		c.Ring(cx, cy, 8, 1.6, col, 1)
		c.Line(cx-8, cy, cx+8, cy, 1.4, col, 1)
		c.Arc(cx+5, cy, 8, 2.3, 3.98, 1.4, col, 1)
		c.Arc(cx-5, cy, 8, -0.84, 0.84, 1.4, col, 1)
	case setTabLook: // palette
		c.Ring(cx, cy, 8, 1.6, col, 1)
		c.Circle(cx-3.5, cy-1.5, 1.6, col, 1)
		c.Circle(cx, cy-4, 1.6, col, 1)
		c.Circle(cx+3.5, cy-1.5, 1.6, col, 1)
	default: // téléphone (télécommande) / MIDI
		c.RRectStroke(cx-5.5, cy-9, 11, 18, 3, 1.6, col, 1)
		c.Line(cx-2, cy+5.5, cx+2, cy+5.5, 1.6, col, 1)
	}
}

// ---------------------------------------------------------------- onglets

func (u *UI) afterAudio() {
	u.touchAudio()
	u.StartAudio()
}

func (u *UI) setAudioTab(s *setRow) {
	a := &u.cfg.Audio
	right := s.x + s.w
	s.rowH = 44
	// beaucoup de claviers ou sorties ASIO : lignes un peu plus serrées pour que tout tienne dans la fenêtre
	rows := 6
	if u.audioAPI() == apiASIO {
		rows++
	}
	need := 32 + rows*s.rowH
	if u.midiDevsSet {
		need += 32 + mini(maxi(len(u.midiDevs), 1), 4)*40 + 50
	}
	if s.y+need > setContentBottom() {
		s.rowH = 36
	}
	defer func() { s.rowH = 0; u.setMidiInSection(s) }()
	s.section("SORTIE AUDIO")
	cy := s.row("Pilote", "")
	apis := u.host.AudioAPIs()
	if len(apis) > 0 && len(apis) <= 4 {
		var labels []string
		cur := 0
		for i, api := range apis {
			labels = append(labels, apiLabel(api))
			if api == u.audioAPI() {
				cur = i
			}
		}
		s.seg("setapi", cy, labels, cur, func(i int) {
			api := apis[i]
			if api == u.audioAPI() {
				return
			}
			a.API, a.Device = api, ""
			if api == apiASIO {
				if a.Buffer == 0 {
					a.Buffer = 128
				}
				if names := u.host.AudioDevices(api); len(names) == 1 {
					a.Device = names[0]
				}
			}
			u.afterAudio()
		})
	} else {
		s.chip("setapi", cy, right, apiLabel(u.audioAPI()), u.openAPIMenu)
	}
	dev := a.Device
	if dev == "" {
		dev = T(defaultDeviceName)
	}
	cy = s.row("Carte son", "")
	s.chip("setdev", cy, right, dev, u.openDeviceMenu)
	cy = s.row("Fréquence", "")
	rateIdx := 0
	var rates []string
	for i, r := range rateChoices[:2] {
		rates = append(rates, fmt.Sprintf("%.1f kHz", float64(r)/1000))
		if r == a.Rate {
			rateIdx = i
		}
	}
	rates[0], rates[1] = "44,1 kHz", "48 kHz"
	if a.Rate != rateChoices[0] && a.Rate != rateChoices[1] {
		s.chip("setrate", cy, right, fmt.Sprintf("%d Hz", a.Rate), u.openRateMenu)
	} else {
		s.seg("setrate", cy, rates, rateIdx, func(i int) { a.Rate = rateChoices[i]; u.afterAudio() })
	}
	cy = s.row("Tampon", "Plus petit = plus rapide")
	bufs := []int{64, 128, 256, 512, 0}
	bi := -1
	var bl []string
	for i, b := range bufs {
		if b == 0 {
			bl = append(bl, T("Auto"))
		} else {
			bl = append(bl, fmt.Sprint(b))
		}
		if b == a.Buffer {
			bi = i
		}
	}
	if bi < 0 {
		s.chip("setbuf", cy, right, Tf("Tampon : %d échantillons (%.1f ms)", a.Buffer, u.bufferMs(a.Buffer)), u.openBufferMenu)
	} else {
		s.seg("setbuf", cy, bl, bi, func(i int) { a.Buffer = bufs[i]; u.afterAudio() })
	}
	cy = s.row("État", "")
	if u.audioErr != "" {
		s.value(cy, u.audioErr, colRed)
	} else {
		s.value(cy, u.audioInfo, colGreen)
	}
	cy = s.row("Tester le son", u.diagText())
	s.btn("settone", cy, right, "Écouter un bip", false, func() {
		u.eng.StartTone()
		u.Toast(T("Bip en cours : l'entends-tu ? Puis rouvre ce menu pour lire le diagnostic."))
	})
	if u.audioAPI() == apiASIO {
		cy = s.row("Sorties ASIO", "")
		x := s.btn("setasiopanel", cy, right, "Panneau du pilote", false, func() { u.host.AudioPanel() })
		s.chip("setpair", cy, x-10, fmt.Sprintf("%d-%d", a.Pair*2+1, a.Pair*2+2), u.openPairMenu)
	}
}

func (u *UI) setSonsTab(s *setRow) {
	right := s.x + s.w
	lib := u.library()
	u.libs.mu.Lock()
	dir, n := lib.Dir, len(lib.Sounds)
	u.libs.mu.Unlock()
	s.section("DOSSIER DE SONS")
	cy := s.row("Dossier", "JB Layer analyse le dossier et range les sons")
	x := s.btn("setlibdir", cy, right, "Changer", true, u.libChooseDir)
	if dir != "" {
		s.chipRaw("setlibopen", cy, x-10, filepath.Base(dir), u.libChooseDir)
	}
	cy = s.row("Contenu", "")
	if dir == "" {
		s.value(cy, T("Dossier de sons : aucun"), colText2)
	} else if busy, k := u.libScanning(); busy {
		s.value(cy, Tf("Analyse des sons… %d", k), colGold)
	} else {
		s.value(cy, Tf("%d sons rangés", n), colGold)
	}
	if dir != "" {
		cy = s.row("Nouveaux sons ajoutés ?", "après avoir ajouté ou retiré des sons")
		s.btn("setrescan", cy, right, "Analyser à nouveau", false, func() { u.libScan(dir) })
	}
	if !featExtras {
		return
	}
	pc := u.padCfg()
	s.section("PADS CONTINUS")
	cy = s.row("Dossier des pads", "un pad par tonalité, majeur et mineur")
	x = s.btn("setpaddir", cy, right, "Changer", true, u.padChooseDir)
	if pc.Dir != "" {
		s.chipRaw("setpadopen", cy, x-10, filepath.Base(pc.Dir), u.padChooseDir)
	}
	if pc.Dir != "" {
		cy = s.row("Tonalités trouvées", "")
		s.value(cy, fmt.Sprintf("%d / 24", pc.count()), colGold)
	}
	cy = s.row("Fenêtre des pads", "tonalités, mode automatique, volume")
	s.btn("setpads", cy, right, "Ouvrir", false, u.OpenPads)
}

func (u *UI) setJeuTab(s *setRow) {
	right := s.x + s.w
	s.rowH = 48 // lignes un peu plus serrées : tous les réglages tiennent dans la fenêtre
	defer func() { s.rowH = 0 }()
	s.section("TOUCHER")
	cy := s.row("Courbe de vélocité", "")
	x := s.btn("setvel", cy, right, "Régler", false, u.OpenVelocity)
	s.c.Text(x-330, cy-10, 320, 20, u.velText(), fontMdB, colGold, 2)
	s.section("MOLETTE ET AFTERTOUCH")
	cy = s.row("Molette de modulation", "")
	s.chip("setwheel", cy, right, u.wheelText(), u.OpenWheel)
	cy = s.row("Aftertouch", "")
	at := []string{T("Les deux"), T("Vibrato"), T("Brillance"), T("Off")}
	s.seg("setat", cy, at, clamp(u.cfg.ATMode, 0, 3), func(i int) {
		u.cfg.ATMode = i
		u.applyPlaying()
		u.dirty = true
	})
	cy = s.row("Intensité de l'aftertouch", "")
	cur := 0
	var al []string
	for i, a := range atAmts {
		al = append(al, fmt.Sprintf("%d %%", int(math.Round(a*100))))
		if math.Abs(a-u.cfg.ATAmt) < 0.01 {
			cur = i
		}
	}
	s.seg("setatamt", cy, al, cur, func(i int) {
		u.cfg.ATAmt = atAmts[i]
		u.applyPlaying()
		u.dirty = true
	})
	s.section("CONTRÔLES")
	cy = s.row("MIDI Learn", "Clic droit sur un réglage → MIDI Learn")
	s.chip("setlearn", cy, right, Tf("%d association(s)", len(u.learnMap())), u.openLearnList)
	cy = s.row("Notation des accords", "")
	cur = 0
	if u.namer.Names[0] == "C" {
		cur = 1
	}
	s.seg("setnot", cy, []string{u.solfegeSample(), "C D E"}, cur, func(i int) {
		if i == 1 {
			u.cfg.Notation = "abc"
		} else {
			u.cfg.Notation = "solfege"
		}
		u.setNotation()
		u.dirty = true
	})
}

// exemple de notation en solfège dans la langue choisie (Do Ré Mi, Dó Ré Mi…)
func (u *UI) solfegeSample() string {
	if CurLang() == langPT {
		return "Dó Ré Mi"
	}
	if CurLang() == langES {
		return "Do Re Mi"
	}
	return "Do Ré Mi"
}

func (u *UI) setLangTab(s *setRow) {
	langs := []struct {
		l    int
		name string
	}{{langFR, "Français"}, {langEN, "English"}, {langES, "Español"}, {langPT, "Português"}}
	s.section("LANGUE")
	cy := s.row("Langue du logiciel", "Tout le logiciel change de langue")
	var names []string
	cur := 0
	for i, l := range langs {
		names = append(names, l.name)
		if CurLang() == l.l {
			cur = i
		}
	}
	s.seg("setlang", cy, names, cur, func(i int) {
		SetLang(langs[i].l)
		u.cfg.Lang = langCode(langs[i].l)
		u.setNotation()
		u.dirty = true
		u.ov.title = T("Paramètres")
		u.ov.hint = T("Échap pour fermer · les changements sont enregistrés tout seuls")
	})
}

func (u *UI) setLookTab(s *setRow) {
	right := s.x + s.w
	cy := s.row("Taille de l'interface", "Auto = remplit l'écran")
	var sl []string
	cur := 0
	for i, v := range uiScaleChoices {
		if v == 0 {
			sl = append(sl, T("Auto"))
		} else {
			sl = append(sl, fmt.Sprintf("%d %%", v))
		}
		if v == u.cfg.UIScale {
			cur = i
		}
	}
	s.seg("setsize", cy, sl, cur, func(i int) { u.setUIScale(uiScaleChoices[i]) })
	s.section("THÈME")
	const cols = 4
	gap := 10
	cw := (s.w - (cols-1)*gap) / cols
	ch := 46
	c := s.c
	for i, th := range uiThemes {
		i, th := i, th
		bx, by := s.x+(i%cols)*(cw+gap), s.y+(i/cols)*(ch+6)
		r := rect{bx, by, cw, ch}
		m := func(col uint32) uint32 { return mapThemeColor(col, th, textThemes[0]) }
		c.NoTheme = true
		c.RRectGrad(float64(bx), float64(by), float64(cw), float64(ch), 8, m(colRow), m(colBg), 1)
		c.RRect(float64(bx+10), float64(by+9), 22, 5, 2.5, m(colGoldHi), 1)
		c.RRect(float64(bx+36), float64(by+9), 12, 5, 2.5, m(colGoldDim), 1)
		sel := m(colLine)
		sw := 1.0
		if i == look.theme {
			sel, sw = m(colGoldHi), 2
		} else if u.hover(r) {
			sel = m(colText2)
		}
		c.RRectStroke(float64(bx), float64(by), float64(cw), float64(ch), 8, sw, sel, 1)
		c.NoTheme = false
		c.Text(bx+10, by+17, cw-16, 15, T(th.name), fontSm, colText, 0)
		c.Text(bx+10, by+31, cw-16, 12, T(th.desc), fontXs, colText2, 0)
		u.reg(region{r: r, id: fmt.Sprintf("setth%d", i), down: func(int, int) { u.setLook(func(c *Config) { c.LookTheme = i }) }})
	}
	s.y += (len(uiThemes)+cols-1)/cols*(ch+6) + 6
	cy = s.row("Écritures et clavier", "couleur des textes, police, couleurs des touches")
	s.chip("setlook", cy, right, u.lookText(), u.OpenLook)
	u.setKbDisplay(s)
}

// setKbDisplay : Paramètres › Apparence › clavier à l'écran. Par défaut tout est masqué :
// le clavier reste propre, seules les touches jouées s'allument.
func (u *UI) setKbDisplay(s *setRow) {
	s.rowH = 40
	defer func() { s.rowH = 0 }()
	s.section("CLAVIER À L'ÉCRAN")
	cy := s.row("Noms des notes sur le clavier", "")
	kn := []string{T("Masqués"), T("Notes jouées"), T("Toutes les touches")}
	s.seg("setkeynames", cy, kn, []int{1, 0, 2}[clamp(u.cfg.KeyNames, 0, 2)], func(i int) {
		u.cfg.KeyNames = []int{1, 0, 2}[i]
		u.bgGen++
		u.dirty = true
	})
	cy = s.row("Repères d'octave", "Do1, Do2… sous les Do")
	s.seg("setkboct", cy, []string{T("Masqués"), T("Affichés")}, b2i(u.cfg.KbOct), func(i int) {
		u.cfg.KbOct = i == 1
		u.bgGen++
		u.dirty = true
	})
	cy = s.row("Couleurs des pistes", "une bande par piste, au-dessus du clavier")
	s.seg("setkbbands", cy, []string{T("Masquées"), T("Affichées")}, b2i(!u.cfg.KbBandsOff), func(i int) {
		u.cfg.KbBandsOff = i == 0
		u.bgGen++
		u.dirty = true
	})
	cy = s.row("Intervalles sous l'accord", "tierce majeure… et degrés 1 3 5 7")
	iv := 0
	if !u.cfg.NoIntervals {
		iv = 1
	}
	s.seg("setintervals", cy, []string{T("Masqués"), T("Affichés")}, iv, func(i int) {
		u.cfg.NoIntervals = i == 0
		u.bgGen++
		u.dirty = true
	})
}

func (u *UI) setMidiTab(s *setRow) {
	right := s.x + s.w
	if !u.Plugin {
		s.section("MIDI")
		ms := u.midiStatus
		if ms == "" {
			ms = T("MIDI : aucun clavier")
		}
		cy := s.row("Clavier MIDI", "")
		x := s.btn("setmidi", cy, right, "Actualiser MIDI", false, func() {
			if u.OnRescan != nil {
				u.OnRescan()
			}
		})
		col := uint32(colRed)
		if u.midiOK {
			col = colGreen
		}
		s.c.Text(s.x+200, cy-10, x-s.x-212, 20, ms, fontSm, col, 2)
		if u.OnBluetooth != nil { // Android : clavier MIDI Bluetooth à rechercher
			cy = s.row("Clavier Bluetooth", "USB : branche-le, il est reconnu tout seul")
			s.btn("setbt", cy, right, "Connecter", false, func() { u.ov = nil; u.OnBluetooth() })
		}
	}
	s.section("TÉLÉCOMMANDE")
	cy := s.row("Layers Remote", "faders, M / S / H, Leslie, presets")
	if u.remoteLinked() {
		s.btn("setremote", cy, right, "Associée", true, u.remoteLink)
	} else {
		s.btn("setremote", cy, right, "Associer", false, u.remoteLink)
	}
	if u.Plugin && u.OnShowLog != nil {
		s.section("AIDE")
		cy = s.row("Journal du plugin", "à envoyer à JB Praise en cas de problème")
		s.btn("setlog", cy, right, "Ouvrir", false, func() { u.ov = nil; u.OnShowLog() })
		s.c.TextRaw(s.x+s.w-520, cy-10, 300, 20, appTitle+" "+buildTag, fontSm, colText2, 2)
	}
}
