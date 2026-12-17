package main

// textes ajoutés en 1.0.2
func init() {
	for k, v := range map[string][3]string{ // EN, ES, PT
		"Noms des notes sur le clavier":            {"Note names on the keyboard", "Nombres de las notas en el teclado", "Nomes das notas no teclado"},
		"Sur les 88 touches du clavier de l'écran": {"On the 88 keys of the on-screen keyboard", "En las 88 teclas del teclado en pantalla", "Nas 88 teclas do teclado na tela"},
		"Masqués":            {"Hidden", "Ocultos", "Ocultos"},
		"Notes jouées":       {"Played notes", "Notas tocadas", "Notas tocadas"},
		"Toutes les touches": {"All keys", "Todas las teclas", "Todas as teclas"},
		// noms des intervalles (ligne sous l'accord) : à l'anglo-saxonne en anglais
		"UNISSON":                   {"UNISON", "UNÍSONO", "UNÍSSONO"},
		"SECONDE MINEURE":           {"MINOR 2ND", "SEGUNDA MENOR", "SEGUNDA MENOR"},
		"SECONDE MAJEURE":           {"MAJOR 2ND", "SEGUNDA MAYOR", "SEGUNDA MAIOR"},
		"TIERCE MINEURE":            {"MINOR 3RD", "TERCERA MENOR", "TERÇA MENOR"},
		"TIERCE MAJEURE":            {"MAJOR 3RD", "TERCERA MAYOR", "TERÇA MAIOR"},
		"QUARTE JUSTE":              {"PERFECT 4TH", "CUARTA JUSTA", "QUARTA JUSTA"},
		"QUINTE DIMINUÉE (TRITON)":  {"DIMINISHED 5TH (TRITONE)", "QUINTA DISMINUIDA (TRITONO)", "QUINTA DIMINUTA (TRÍTONO)"},
		"QUINTE JUSTE":              {"PERFECT 5TH", "QUINTA JUSTA", "QUINTA JUSTA"},
		"SIXTE MINEURE":             {"MINOR 6TH", "SEXTA MENOR", "SEXTA MENOR"},
		"SIXTE MAJEURE":             {"MAJOR 6TH", "SEXTA MAYOR", "SEXTA MAIOR"},
		"SEPTIÈME MINEURE":          {"MINOR 7TH", "SÉPTIMA MENOR", "SÉTIMA MENOR"},
		"SEPTIÈME MAJEURE":          {"MAJOR 7TH", "SÉPTIMA MAYOR", "SÉTIMA MAIOR"},
		"OCTAVE":                    {"OCTAVE", "OCTAVA", "OITAVA"},
		"NEUVIÈME MINEURE":          {"MINOR 9TH", "NOVENA MENOR", "NONA MENOR"},
		"NEUVIÈME MAJEURE":          {"MAJOR 9TH", "NOVENA MAYOR", "NONA MAIOR"},
		"DIXIÈME MINEURE":           {"MINOR 10TH", "DÉCIMA MENOR", "DÉCIMA MENOR"},
		"DIXIÈME MAJEURE":           {"MAJOR 10TH", "DÉCIMA MAYOR", "DÉCIMA MAIOR"},
		"ONZIÈME JUSTE":             {"PERFECT 11TH", "UNDÉCIMA JUSTA", "DÉCIMA PRIMEIRA JUSTA"},
		"ONZIÈME AUGMENTÉE":         {"AUGMENTED 11TH", "UNDÉCIMA AUMENTADA", "DÉCIMA PRIMEIRA AUMENTADA"},
		"DOUZIÈME JUSTE":            {"PERFECT 12TH", "DUODÉCIMA JUSTA", "DÉCIMA SEGUNDA JUSTA"},
		"TREIZIÈME MINEURE":         {"MINOR 13TH", "DECIMOTERCERA MENOR", "DÉCIMA TERCEIRA MENOR"},
		"TREIZIÈME MAJEURE":         {"MAJOR 13TH", "DECIMOTERCERA MAYOR", "DÉCIMA TERCEIRA MAIOR"},
		"QUATORZIÈME MINEURE":       {"MINOR 14TH", "DECIMOCUARTA MENOR", "DÉCIMA QUARTA MENOR"},
		"QUATORZIÈME MAJEURE":       {"MAJOR 14TH", "DECIMOCUARTA MAYOR", "DÉCIMA QUARTA MAIOR"},
		"DOUBLE OCTAVE":             {"DOUBLE OCTAVE", "DOBLE OCTAVA", "OITAVA DUPLA"},
		"Intervalles sous l'accord": {"Intervals under the chord", "Intervalos bajo el acorde", "Intervalos sob o acorde"},
		"Nom de l'intervalle (tierce majeure…) et degrés (1 3 5 7)": {"Interval name (major 3rd…) and degrees (1 3 5 7)", "Nombre del intervalo (tercera mayor…) y grados (1 3 5 7)", "Nome do intervalo (terça maior…) e graus (1 3 5 7)"},
		"Affichés":  {"Shown", "Visibles", "Visíveis"},
		"pistes %s": {"tracks %s", "pistas %s", "faixas %s"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
