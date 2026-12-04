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

// fenêtre des Paramètres (onglets)
func init() {
	for k, v := range map[string][3]string{
		"%d association(s)":      {"%d mapping(s)", "%d asignación(es)", "%d associação(ões)"},
		"AIDE":                   {"HELP", "AYUDA", "AJUDA"},
		"Aftertouch":             {"Aftertouch", "Aftertouch", "Aftertouch"},
		"Analyse des sons… %d":   {"Scanning sounds… %d", "Analizando sonidos… %d", "Analisando sons… %d"},
		"Analyser à nouveau":     {"Scan again", "Analizar de nuevo", "Analisar de novo"},
		"Apparence":              {"Appearance", "Apariencia", "Aparência"},
		"Associer":               {"Pair", "Vincular", "Associar"},
		"Associée":               {"Paired", "Vinculado", "Associado"},
		"Auto = remplit l'écran": {"Auto = fills the screen", "Auto = llena la pantalla", "Auto = preenche a tela"},
		"CONTRÔLES":              {"CONTROLS", "CONTROLES", "CONTROLES"},
		"Carte son":              {"Sound card", "Tarjeta de sonido", "Placa de som"},
		"Changer":                {"Change", "Cambiar", "Alterar"},
		"Clavier Bluetooth":      {"Bluetooth keyboard", "Teclado Bluetooth", "Teclado Bluetooth"},
		"Clavier MIDI":           {"MIDI keyboard", "Teclado MIDI", "Teclado MIDI"},
		"Clic droit sur un réglage → MIDI Learn": {"Right-click a control → MIDI Learn", "Clic derecho en un control → MIDI Learn", "Clique direito em um controle → MIDI Learn"},
		"Connecter":                 {"Connect", "Conectar", "Conectar"},
		"Contenu":                   {"Contents", "Contenido", "Conteúdo"},
		"DOSSIER DE SONS":           {"SOUND FOLDER", "CARPETA DE SONIDOS", "PASTA DE SONS"},
		"Dossier":                   {"Folder", "Carpeta", "Pasta"},
		"Dossier des pads":          {"Pads folder", "Carpeta de pads", "Pasta dos pads"},
		"Fenêtre des pads":          {"Pads window", "Ventana de pads", "Janela dos pads"},
		"Intensité de l'aftertouch": {"Aftertouch amount", "Intensidad del aftertouch", "Intensidade do aftertouch"},
		"Jeu au clavier":            {"Playing", "Tocar", "Tocar"},
		"LANGUE":                    {"LANGUAGE", "IDIOMA", "IDIOMA"},
		"Langue du logiciel":        {"Software language", "Idioma del programa", "Idioma do programa"},
		"Layers Keys analyse le dossier et range les sons": {"Layers Keys scans the folder and sorts the sounds", "Layers Keys analiza la carpeta y ordena los sonidos", "O Layers Keys analisa a pasta e organiza os sons"},
		"Les deux":                          {"Both", "Ambos", "Ambos"},
		"MIDI · Remote":                     {"MIDI · Remote", "MIDI · Remote", "MIDI · Remote"},
		"MOLETTE ET AFTERTOUCH":             {"WHEEL AND AFTERTOUCH", "RUEDA Y AFTERTOUCH", "RODA E AFTERTOUCH"},
		"Notation des accords":              {"Chord notation", "Notación de acordes", "Notação dos acordes"},
		"Nouveaux sons ajoutés ?":           {"Added new sounds?", "¿Añadiste sonidos?", "Adicionou sons?"},
		"Off":                               {"Off", "Off", "Off"},
		"PADS CONTINUS":                     {"CONTINUOUS PADS", "PADS CONTINUOS", "PADS CONTÍNUOS"},
		"Panneau du pilote":                 {"Driver panel", "Panel del driver", "Painel do driver"},
		"Pilote":                            {"Driver", "Driver", "Driver"},
		"Plus petit = plus rapide":          {"Smaller = faster", "Más pequeño = más rápido", "Menor = mais rápido"},
		"Régler":                            {"Adjust", "Ajustar", "Ajustar"},
		"SORTIE AUDIO":                      {"AUDIO OUTPUT", "SALIDA DE AUDIO", "SAÍDA DE ÁUDIO"},
		"Sorties ASIO":                      {"ASIO outputs", "Salidas ASIO", "Saídas ASIO"},
		"THÈME":                             {"THEME", "TEMA", "TEMA"},
		"TOUCHER":                           {"TOUCH", "TACTO", "TOQUE"},
		"Tampon":                            {"Buffer", "Búfer", "Buffer"},
		"Tester le son":                     {"Test the sound", "Probar el sonido", "Testar o som"},
		"Tonalités trouvées":                {"Keys found", "Tonalidades encontradas", "Tonalidades encontradas"},
		"Tout le logiciel change de langue": {"The whole software changes language", "Todo el programa cambia de idioma", "Todo o programa muda de idioma"},
		"TÉLÉCOMMANDE":                      {"REMOTE", "CONTROL REMOTO", "CONTROLE REMOTO"},
		"couleur des textes, police, couleurs des touches":                {"text color, font, key colors", "color de los textos, fuente, colores de las teclas", "cor dos textos, fonte, cores das teclas"},
		"Échap pour fermer · les changements sont enregistrés tout seuls": {"Esc to close · changes are saved automatically", "Esc para cerrar · los cambios se guardan solos", "Esc para fechar · as alterações são salvas automaticamente"},
		"Écouter un bip":       {"Play a beep", "Escuchar un pitido", "Ouvir um bipe"},
		"Écritures et clavier": {"Text and keyboard", "Textos y teclado", "Textos e teclado"},
		"État":                 {"Status", "Estado", "Estado"},
	} {
		trTable[k] = [2]string{v[0], v[1]}
		ptTable[k] = v[2]
	}
}
