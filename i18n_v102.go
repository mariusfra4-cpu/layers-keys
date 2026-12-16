package main

// textes ajoutés en 1.0.2 : outils de scène, intervalles
func init() {
	for k, v := range map[string][3]string{ // EN, ES, PT
		"TONALITÉ":   {"KEY", "TONO", "TOM"},
		"FONDU":      {"FADE", "FUNDIDO", "FADE"},
		"ANNULER":    {"CANCEL", "CANCELAR", "CANCELAR"},
		"VERROU":     {"LOCK", "BLOQUEO", "BLOQUEIO"},
		"VERROUILLÉ": {"LOCKED", "BLOQUEADO", "BLOQUEADO"},
		"Écran verrouillé : seuls le clavier et les presets répondent":       {"Screen locked: only the keyboard and presets respond", "Pantalla bloqueada: solo responden el teclado y los presets", "Tela bloqueada: só o teclado e os presets respondem"},
		"Écran verrouillé : clique sur VERROUILLÉ en bas pour déverrouiller": {"Screen locked: click LOCKED at the bottom to unlock", "Pantalla bloqueada: haz clic en BLOQUEADO abajo para desbloquear", "Tela bloqueada: clique em BLOQUEADO embaixo para desbloquear"},
		"UNISSON":          {"UNISON", "UNÍSONO", "UNÍSSONO"},
		"OCTAVE":           {"OCTAVE", "OCTAVA", "OITAVA"},
		"SECONDE MINEURE":  {"MINOR 2ND", "SEGUNDA MENOR", "SEGUNDA MENOR"},
		"SECONDE MAJEURE":  {"MAJOR 2ND", "SEGUNDA MAYOR", "SEGUNDA MAIOR"},
		"TIERCE MINEURE":   {"MINOR 3RD", "TERCERA MENOR", "TERÇA MENOR"},
		"TIERCE MAJEURE":   {"MAJOR 3RD", "TERCERA MAYOR", "TERÇA MAIOR"},
		"QUARTE JUSTE":     {"PERFECT 4TH", "CUARTA JUSTA", "QUARTA JUSTA"},
		"TRITON":           {"TRITONE", "TRITONO", "TRÍTONO"},
		"QUINTE JUSTE":     {"PERFECT 5TH", "QUINTA JUSTA", "QUINTA JUSTA"},
		"SIXTE MINEURE":    {"MINOR 6TH", "SEXTA MENOR", "SEXTA MENOR"},
		"SIXTE MAJEURE":    {"MAJOR 6TH", "SEXTA MAYOR", "SEXTA MAIOR"},
		"SEPTIÈME MINEURE": {"MINOR 7TH", "SÉPTIMA MENOR", "SÉTIMA MENOR"},
		"SEPTIÈME MAJEURE": {"MAJOR 7TH", "SÉPTIMA MAYOR", "SÉTIMA MAIOR"},
	} {
		if _, ok := trTable[k]; ok && k == "OCTAVE" {
			continue // déjà traduit
		}
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
