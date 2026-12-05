package main

// Largeur réelle d'un texte (mêmes polices intégrées sur Windows et Mac) : sert à choisir
// entre une ou deux lignes (noms des presets).

import (
	"sync"

	"golang.org/x/image/font"
	"golang.org/x/image/font/opentype"
)

var measureFaces sync.Map // [3]int{fam, font, taille %} → font.Face

func textWidth(s string, fnt int) int {
	fam := curFam()
	var data []byte
	bold := fnt != fontMd
	switch fam {
	case famModern:
		data = fontRegularData
		if bold {
			data = fontBoldData
		}
	case famRound:
		data = fontRoundData
		if bold {
			data = fontRoundBoldData
		}
	case famInter:
		data = fontInterData
		if bold {
			data = fontInterBoldData
		}
	default:
		return int(float64(approxTextW(s, fnt)) * textScale())
	}
	px := [nFonts]float64{10, 11, 13, 13, 16, 24, 34}[fnt] * textScale()
	key := [3]int{fam, fnt, int(textScale() * 100)}
	f, ok := measureFaces.Load(key)
	if !ok {
		ft, err := opentype.Parse(data)
		if err != nil {
			return approxTextW(s, fnt)
		}
		fc, err := opentype.NewFace(ft, &opentype.FaceOptions{Size: px, DPI: 72})
		if err != nil {
			return approxTextW(s, fnt)
		}
		f, _ = measureFaces.LoadOrStore(key, fc)
	}
	return font.MeasureString(f.(font.Face), s).Ceil()
}
