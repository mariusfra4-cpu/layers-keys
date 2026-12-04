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

// noms et ambiances des nouveaux thèmes
func init() {
	for k, v := range map[string][3]string{
		"Noir & Or":              {"Black & Gold", "Negro y Oro", "Preto e Ouro"},
		"studio noir":            {"black studio", "estudio negro", "estúdio preto"},
		"Noir & Vert LED":        {"Black & LED Green", "Negro y Verde LED", "Preto e Verde LED"},
		"console, lumière verte": {"console, green light", "consola, luz verde", "console, luz verde"},
		"Noir & Rouge scène":     {"Black & Stage Red", "Negro y Rojo escenario", "Preto e Vermelho palco"},
		"clavier de scène":       {"stage keyboard", "teclado de escenario", "teclado de palco"},
		"Noir & Orange ampli":    {"Black & Amp Orange", "Negro y Naranja ampli", "Preto e Laranja amplificador"},
		"ampli à lampes":         {"tube amp", "amplificador de válvulas", "amplificador valvulado"},
		"Acier & Cyan":           {"Steel & Cyan", "Acero y Cian", "Aço e Ciano"},
		"synthé moderne":         {"modern synth", "sintetizador moderno", "sintetizador moderno"},
		"Carbone & Blanc":        {"Carbon & White", "Carbono y Blanco", "Carbono e Branco"},
		"sobre, pro":             {"sober, pro", "sobrio, pro", "sóbrio, profissional"},
		"Noir & Bleu électrique": {"Black & Electric Blue", "Negro y Azul eléctrico", "Preto e Azul elétrico"},
		"nuit, néon":             {"night, neon", "noche, neón", "noite, neon"},
		"Vert console":           {"Console Green", "Verde consola", "Verde console"},
		"Le thème change les fonds, les cadres, les boutons et les curseurs.": {"The theme changes backgrounds, frames, buttons and sliders.", "El tema cambia los fondos, los marcos, los botones y los cursores.", "O tema muda os fundos, as molduras, os botões e os cursores."},
		"Le clavier garde ses couleurs (onglet Clavier).":                     {"The keyboard keeps its colors (Keyboard tab).", "El teclado conserva sus colores (pestaña Teclado).", "O teclado mantém suas cores (aba Teclado)."},
		"table de mixage":  {"mixing desk", "mesa de mezcla", "mesa de som"},
		"Bleu nuit":        {"Midnight Blue", "Azul noche", "Azul noite"},
		"presque noir":     {"almost black", "casi negro", "quase preto"},
		"Bleu royal":       {"Royal Blue", "Azul real", "Azul royal"},
		"bleu vif, noir":   {"bright blue, black", "azul vivo, negro", "azul vivo, preto"},
		"Bleu acier":       {"Steel Blue", "Azul acero", "Azul aço"},
		"bleu clair, noir": {"light blue, black", "azul claro, negro", "azul claro, preto"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}

func init() {
	for k, v := range map[string][3]string{
		"La nouvelle taille s'appliquera à la prochaine ouverture du plugin": {"The new size will apply the next time the plugin opens", "El nuevo tamaño se aplicará la próxima vez que abras el plugin", "O novo tamanho será aplicado na próxima abertura do plugin"},
		"Taille de l'interface": {"Interface size", "Tamaño de la interfaz", "Tamanho da interface"},
		"Auto":                  {"Auto", "Auto", "Auto"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
