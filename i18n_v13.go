package main

// textes ajoutés : fader console, bouton TOUT ARRÊTER, enregistrement (plugin)
func init() {
	for k, v := range map[string][3]string{ // EN, ES, PT
		"TOUT ARRÊTER":                          {"STOP ALL", "PARAR TODO", "PARAR TUDO"},
		"notes bloquées":                        {"stuck notes", "notas trabadas", "notas presas"},
		"Tout le son est coupé":                 {"All sound stopped", "Todo el sonido se ha cortado", "Todo o som foi cortado"},
		"Enregistrer le preset %d":              {"Save preset %d", "Guardar el preset %d", "Salvar o preset %d"},
		"gardé dans le projet du logiciel hôte": {"kept in the host project", "guardado en el proyecto del programa anfitrión", "guardado no projeto do programa anfitrião"},
		"Enregistrer dans un fichier…":          {"Save to a file…", "Guardar en un archivo…", "Salvar em um arquivo…"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
