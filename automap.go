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

// trackFamily : famille du son chargé sur la piste i (colonne de la bibliothèque si le son y est rangé)
func (u *UI) trackFamily(i int) int {
	sc := u.srcCfg[i]
	switch sc.Kind {
	case "builtin":
		b := clamp(sc.Builtin, 0, nInst-1)
		if k := catFromName(instLabels[b]); k >= 0 {
			return k
		}
		if k := catFromName(instCats[b]); k >= 0 {
			return k
		}
		return catOther
	case "sf2", "audio":
		if lib := u.library(); lib != nil {
			u.libs.mu.Lock()
			for _, s := range lib.Sounds {
				if s.File == sc.File && (sc.Kind == "audio" || (s.Bank == sc.Bank && s.Prog == sc.Prog)) {
					u.libs.mu.Unlock()
					return s.Cat
				}
			}
			u.libs.mu.Unlock()
		}
		return libCat(sc.Name, sc.File, sc.Kind == "sf2", sc.Bank, sc.Prog, 1, nil)
	}
	return catOther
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
	ch := u.eng.ch[i]
	ch.ModFX = fam == catPad
	ch.AT = aftertouchFor(fam)
	c := u.fxAt(i)
	if on := fam == catOrgan; c.Leslie.On != on {
		c.Leslie.On = on
		u.eng.SetFX(i, *c)
	}
}
