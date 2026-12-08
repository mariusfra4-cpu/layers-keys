package main

// « Nettoyer les noms » : mêmes règles que l'affichage de Layers Keys, mais écrites dans le fichier.

import (
	"fmt"
	"regexp"
	"strings"
	"unicode"
)

var (
	reSerial  = regexp.MustCompile(`^\s*[A-Za-z]{0,2}\d{1,4}[\s_\-.:)\]]+`)
	reSeps    = regexp.MustCompile(`[_]+|\s+-+\s*|\s*-+\s+|\s{2,}`)
	reBy      = regexp.MustCompile(`(?i)\s*[\(\[]?\s*(?:prod\.?\s+)?\b(?:by|par)\s+[^\s()\[\]]+(?:\s+[^\s()\[\]]+){0,1}\s*[\)\]]?\s*$`)
	reTimbre  = regexp.MustCompile(`(?i)\btimb(?:r(?:e|es)?)?\b`)
	reContact = regexp.MustCompile(`(?i)[\(\[]?\s*\b(?:contact|kontakt)\b\s*[\)\]]?`)
	reGFX     = regexp.MustCompile(`(?i)(?:^|[^a-z0-9])gfx[\s_\-.:]*\d{0,4}(?:[\s_\-.:)]+|$)`)
	reByEnd   = regexp.MustCompile(`[\s(\[]+(?:prod\.?\s+)?(?:by|BY|par|PAR)\s*[\)\]]?\s*$`)
	// la fin « by … » est gardée si c'est un mot de son (« Stand By Me Piano »)
	reSoundWord = regexp.MustCompile(`(?i)piano|pad|organ|orgue|string|synth|bass|basse|lead|bell|choir|brass|keys|rhodes|epiano|guitar|flute|sax|drum`)
)

func hasLetter(s string) bool { return strings.IndexFunc(s, unicode.IsLetter) >= 0 }

func CleanName(s string) string {
	o := strings.TrimSpace(s)
	if t := reGFX.ReplaceAllString(o, " "); hasLetter(t) {
		o = strings.TrimSpace(t)
	}
	if t := reSerial.ReplaceAllString(o, ""); hasLetter(t) {
		o = t
	}
	o = reSeps.ReplaceAllString(o, " ")
	if m := reBy.FindStringIndex(o); m != nil && m[0] > 0 {
		if t := o[:m[0]]; hasLetter(t) && !reSoundWord.MatchString(o[m[0]:]) {
			o = t
		}
	}
	if t := reByEnd.ReplaceAllString(o, ""); hasLetter(t) {
		o = t
	}
	if t := reTimbre.ReplaceAllString(o, " "); hasLetter(t) {
		o = t
	}
	if t := reContact.ReplaceAllString(o, " "); hasLetter(t) {
		o = t
	}
	o = strings.ReplaceAll(o, "-", " ")
	w := strings.Fields(o)
	for i, x := range w {
		r := []rune(x)
		if len(r) >= 4 && strings.ToUpper(x) == x && hasLetter(x) && strings.IndexFunc(x, unicode.IsDigit) < 0 {
			w[i] = string(r[0]) + strings.ToLower(string(r[1:]))
		}
	}
	if o = strings.Join(w, " "); o == "" {
		return strings.TrimSpace(s)
	}
	return o
}

// NumberedName : « Worship 01 », « Worship 02 »… (coupé pour tenir dans 20 octets avec le numéro)
func NumberedName(base string, i, total int) string {
	num := fmt.Sprintf("%02d", i)
	if total >= 100 {
		num = fmt.Sprintf("%03d", i)
	}
	base = strings.TrimSpace(base)
	for len(base)+1+len(num) > 20 && base != "" {
		r := []rune(base)
		base = strings.TrimSpace(string(r[:len(r)-1]))
	}
	if base == "" {
		return num
	}
	return base + " " + num
}
