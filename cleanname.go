package main

// Noms de sons propres : sans numéro de série devant (C082, G004, 054…), sans « _ » ni « - » de séparation.
// Le fichier n'est pas touché : seul l'affichage change.

import (
	"regexp"
	"strings"
	"unicode"
)

var (
	reSerial = regexp.MustCompile(`^\s*[A-Za-z]{0,2}\d{1,4}[\s_\-.:)\]]+`)
	reSeps   = regexp.MustCompile(`[_]+|\s+-+\s*|\s*-+\s+|\s{2,}`)
	// signature de l'auteur à la fin : « by Neto », « (by JB) », « prod. by X », « par X »
	reBy = regexp.MustCompile(`(?i)\s*[\(\[]?\s*(?:prod\.?\s+)?\b(?:by|par)\s+[^\s()\[\]]+(?:\s+[^\s()\[\]]+){0,1}\s*[\)\]]?\s*$`)
	// mot « Timbre » (souvent coupé en « Timbr », « Timb » par la limite de 20 lettres des SF2)
	reTimbre = regexp.MustCompile(`(?i)\btimb(?:r(?:e|es)?)?\b`)
	// « Contact » / « Kontakt » (nom du lecteur d'échantillons d'origine), devant, au milieu ou à la fin
	reContact = regexp.MustCompile(`(?i)[\(\[]?\s*\b(?:contact|kontakt)\b\s*[\)\]]?`)
	// préfixe de banque « GFX », avec ou sans numéro (« GFX 4 PAD Shimmer », « GFX_12 Bell »)
	reGFX = regexp.MustCompile(`(?i)(?:^|[^a-z0-9])gfx[\s_\-.:]*\d{0,4}(?:[\s_\-.:)]+|$)`)
	// « by » ou « par » seul à la fin (signature coupée : « VP Soft Pad S90 by ») ; « Stand By » reste
	reByEnd = regexp.MustCompile(`[\s(\[]+(?:prod\.?\s+)?(?:by|BY|par|PAR)\s*[\)\]]?\s*$`)
)

func soundName(s string) string {
	o := strings.TrimSpace(s)
	if isUserName(o) {
		return o // nom donné par l'utilisateur : affiché tel quel
	}
	if t := reGFX.ReplaceAllString(o, " "); strings.IndexFunc(t, unicode.IsLetter) >= 0 {
		o = strings.TrimSpace(t)
	}
	if t := reSerial.ReplaceAllString(o, ""); strings.TrimFunc(t, func(r rune) bool { return !unicode.IsLetter(r) }) != "" {
		o = t
	}
	o = reSeps.ReplaceAllString(o, " ")
	if m := reBy.FindStringIndex(o); m != nil && m[0] > 0 { // jamais quand le nom commence par « By »
		// la fin n'est pas une signature si elle contient un mot de son (« Stand By Me Piano »)
		if t := o[:m[0]]; strings.IndexFunc(t, unicode.IsLetter) >= 0 && catFromName(o[m[0]:]) < 0 && iconFromName(o[m[0]:]) < 0 {
			o = t
		}
	}
	if t := reByEnd.ReplaceAllString(o, ""); strings.IndexFunc(t, unicode.IsLetter) >= 0 {
		o = t
	}
	if t := reTimbre.ReplaceAllString(o, " "); strings.IndexFunc(t, unicode.IsLetter) >= 0 {
		o = t
	}
	if t := reContact.ReplaceAllString(o, " "); strings.IndexFunc(t, unicode.IsLetter) >= 0 {
		o = t
	}
	o = strings.ReplaceAll(o, "-", " ")
	o = strings.Join(strings.Fields(o), " ")
	// MOTS EN MAJUSCULES (4 lettres et plus) → Majuscule au début
	w := strings.Fields(o)
	for i, x := range w {
		r := []rune(x)
		if len(r) >= 4 && strings.ToUpper(x) == x && strings.IndexFunc(x, unicode.IsLetter) >= 0 && strings.IndexFunc(x, unicode.IsDigit) < 0 {
			w[i] = string(r[0]) + strings.ToLower(string(r[1:]))
		}
	}
	if o = strings.Join(w, " "); o == "" {
		return strings.TrimSpace(s)
	}
	return o
}
