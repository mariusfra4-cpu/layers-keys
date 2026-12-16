package main

// textes ajoutés en 1.0.2 : outils de scène
func init() {
	for k, v := range map[string][3]string{ // EN, ES, PT
		"TONALITÉ":   {"KEY", "TONO", "TOM"},
		"FONDU":      {"FADE", "FUNDIDO", "FADE"},
		"ANNULER":    {"CANCEL", "CANCELAR", "CANCELAR"},
		"VERROU":     {"LOCK", "BLOQUEO", "BLOQUEIO"},
		"VERROUILLÉ": {"LOCKED", "BLOQUEADO", "BLOQUEADO"},
		"Écran verrouillé : seuls le clavier et les presets répondent":       {"Screen locked: only the keyboard and presets respond", "Pantalla bloqueada: solo responden el teclado y los presets", "Tela bloqueada: só o teclado e os presets respondem"},
		"Écran verrouillé : clique sur VERROUILLÉ en bas pour déverrouiller": {"Screen locked: click LOCKED at the bottom to unlock", "Pantalla bloqueada: haz clic en BLOQUEADO abajo para desbloquear", "Tela bloqueada: clique em BLOQUEADO embaixo para desbloquear"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
