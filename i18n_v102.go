package main

// textes ajoutés en 1.0.2
func init() {
	for k, v := range map[string][3]string{ // EN, ES, PT
		"Noms des notes sur le clavier":            {"Note names on the keyboard", "Nombres de las notas en el teclado", "Nomes das notas no teclado"},
		"Sur les 88 touches du clavier de l'écran": {"On the 88 keys of the on-screen keyboard", "En las 88 teclas del teclado en pantalla", "Nas 88 teclas do teclado na tela"},
		"Masqués":            {"Hidden", "Ocultos", "Ocultos"},
		"Notes jouées":       {"Played notes", "Notas tocadas", "Notas tocadas"},
		"Toutes les touches": {"All keys", "Todas las teclas", "Todas as teclas"},
		"pistes %s":          {"tracks %s", "pistas %s", "faixas %s"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
