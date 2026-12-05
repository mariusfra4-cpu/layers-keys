package main

// Réglages automatiques selon la famille du son de chaque piste (plus de boutons LESLIE, MOD FX, AFTER) :
//   orgue       → Leslie allumé (lent) ; la molette règle sa vitesse (Leslie seulement sur les orgues)
//   pad         → la molette ouvre le son au-dessus de son état d'origine, sans vibrato
//   autres sons → la molette agit normalement (modulation / vibrato)
//   aftertouch  → automatique sur pad, lead, synthé, strings, cuivres & vents, chœur (si le clavier en envoie)

import "strings"

const (
	wheelNone    = iota // la molette ne change rien
	wheelVibrato        // modulation
	wheelCutoff         // ouverture du son
	wheelLeslie         // vitesse du Leslie
)

type famCache struct {
	ok    bool
	lib   *Library
	sc    SrcCfg
	fam   int
	inLib bool
}

// trackFamily : famille du son chargé sur la piste i. Si le son est rangé dans la bibliothèque, c'est sa
// rangée qui décide (un son glissé dans une autre rangée change de famille). Gardé en mémoire : la
// bibliothèque est remplacée (nouvelle adresse) à chaque changement.
func (u *UI) trackFamily(i int) int {
	f, _ := u.trackFamilyLib(i)
	return f
}

func (u *UI) trackFamilyLib(i int) (int, bool) {
	sc := u.srcCfg[i]
	u.libs.mu.Lock()
	lib := u.libs.lib
	u.libs.mu.Unlock()
	if c := &u.famC[i]; c.ok && c.lib == lib && c.sc == sc {
		return c.fam, c.inLib
	}
	fam, in := catOther, false
	switch sc.Kind {
	case "builtin":
		b := clamp(sc.Builtin, 0, nInst-1)
		if k := catFromName(instLabels[b]); k >= 0 {
			fam = k
		} else if k := catFromName(instCats[b]); k >= 0 {
			fam = k
		}
	case "sf2", "audio":
		found := false
		if lib != nil {
			u.libs.mu.Lock()
			for _, s := range lib.Sounds {
				if s.File == sc.File && (sc.Kind == "audio" || (s.Bank == sc.Bank && s.Prog == sc.Prog)) {
					fam, found = s.Cat, true
					break
				}
			}
			u.libs.mu.Unlock()
		}
		if !found {
			fam = libCat(sc.Name, sc.File, sc.Kind == "sf2", sc.Bank, sc.Prog, 1, nil)
		}
		in = found
	}
	u.famC[i] = famCache{ok: true, lib: lib, sc: sc, fam: fam, inLib: in}
	return fam, in
}

// trackIcon : icône d'une piste. Un son rangé dans la bibliothèque prend l'icône de sa rangée
// (flûtes et autres vents : icône de flûte dans la rangée des cuivres).
func (u *UI) trackIcon(i int) int {
	fam, in := u.trackFamilyLib(i)
	if !in || fam < 0 || fam >= nCat {
		return u.icon(i)
	}
	sc := u.srcCfg[i]
	if fam == catBrass && isWind(sc.Name, sc.File, sc.Kind == "sf2", sc.Bank, sc.Prog) {
		return icWind
	}
	return catIcons[fam]
}

// autoSync : si la famille d'une piste a changé (nouveau son, son rangé ailleurs), les règles sont réappliquées
func (u *UI) autoSync() {
	for i := 0; i < nCh; i++ {
		if u.famApplied[i] != u.trackFamily(i)+1 {
			u.autoApply(i)
		}
	}
}

func wheelRoleOf(fam int) int {
	switch fam {
	case catOrgan:
		return wheelLeslie
	case catPad:
		return wheelCutoff
	}
	return wheelVibrato
}

func aftertouchFor(fam int) bool {
	switch fam {
	case catPad, catLead, catSynth, catStrings, catBrass, catChoir:
		return true
	}
	return false
}

var wheelRoleNames = [...]string{"MOLETTE : AUCUN EFFET", "MOLETTE : VIBRATO", "MOLETTE : OUVERTURE DU PAD", "MOLETTE : VITESSE DU LESLIE"}

// autoInfo : la ligne affichée dans le panneau Réglages (ce que font la molette et la pression sur cette piste)
func (u *UI) autoInfo(i int) string {
	fam := u.trackFamily(i)
	s := T(wheelRoleNames[wheelRoleOf(fam)])
	if aftertouchFor(fam) {
		s += "  ·  " + T("AFTERTOUCH")
	}
	return strings.TrimSpace(s)
}

// autoApply : applique les règles automatiques à la piste i (à chaque nouveau son et à l'ouverture d'un projet)
func (u *UI) autoApply(i int) {
	fam := u.trackFamily(i)
	u.famApplied[i] = fam + 1
	ch := u.eng.ch[i]
	ch.ModFX = fam == catPad
	ch.AT = aftertouchFor(fam)
	c := u.fxAt(i)
	if on := fam == catOrgan; c.Leslie.On != on {
		c.Leslie.On = on
		u.eng.SetFX(i, *c)
	}
}
