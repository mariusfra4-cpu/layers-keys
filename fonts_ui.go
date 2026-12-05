package main

// Polices de l'interface, intégrées au logiciel (Windows, Mac, Android) :
//   Inter (par défaut, « Moderne ») et Nunito (« Arrondie », au choix dans Paramètres › Apparence).
// Licences libres SIL OFL 1.1 (fonts/).

import (
	_ "embed"
	"unicode"
)

//go:embed fonts/Jost-Medium.ttf
var fontRegularData []byte

//go:embed fonts/Jost-Bold.ttf
var fontBoldData []byte

//go:embed fonts/Inter-Regular.otf
var fontInterData []byte

//go:embed fonts/Inter-Bold.otf
var fontInterBoldData []byte

//go:embed fonts/Nunito-Bold.ttf
var fontRoundData []byte

//go:embed fonts/Nunito-Black.ttf
var fontRoundBoldData []byte

// textTracking : espace ajouté entre les lettres (en points de l'interface) : les petites étiquettes
// en majuscules (PAN, OCTAVE, VOLUME…) sont espacées, comme sur les consoles de studio
func textTracking(t TextCmd) float64 {
	if (t.Fam != famModern && t.Fam != famRound && t.Fam != famInter) || (t.Font != fontXs && t.Font != fontSm) {
		return 0
	}
	letters := 0
	for _, r := range t.S {
		if unicode.IsLower(r) {
			return 0
		}
		if unicode.IsLetter(r) {
			letters++
		}
	}
	if letters < 2 {
		return 0
	}
	if t.Font == fontXs {
		return 2.6
	}
	return 1.8
}
