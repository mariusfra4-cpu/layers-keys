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
)

func soundName(s string) string {
	o := strings.TrimSpace(s)
	if t := reSerial.ReplaceAllString(o, ""); strings.TrimFunc(t, func(r rune) bool { return !unicode.IsLetter(r) }) != "" {
		o = t
	}
	o = reSeps.ReplaceAllString(o, " ")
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
