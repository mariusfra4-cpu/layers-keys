package main

// textes ajoutés : entrée MIDI (Paramètres › Audio)
func init() {
	for k, v := range map[string][3]string{ // EN, ES, PT
		"ENTRÉE MIDI": {"MIDI INPUT", "ENTRADA MIDI", "ENTRADA MIDI"},
		"CORBEILLE":   {"TRASH", "PAPELERA", "LIXEIRA"},
		"« %s » supprimé définitivement de l'ordinateur":                                                               {"“%s” permanently deleted from the computer", "«%s» eliminado definitivamente del ordenador", "«%s» apagado definitivamente do computador"},
		"« %s » : fichier bloqué par un autre logiciel (Ableton ?). Ferme-le : il sera supprimé au prochain démarrage": {"“%s”: file locked by another program (Ableton?). Close it: it will be deleted at next launch", "«%s»: archivo bloqueado por otro programa (¿Ableton?). Ciérralo: se borrará al próximo inicio", "«%s»: arquivo bloqueado por outro programa (Ableton?). Feche-o: será apagado na próxima abertura"},
		"« %s » NON supprimé : %s": {"“%s” NOT deleted: %s", "«%s» NO eliminado: %s", "«%s» NÃO apagado: %s"},
		"fichier bloqué":           {"file locked", "archivo bloqueado", "arquivo bloqueado"},
		"Nom du son":               {"Sound name", "Nombre del sonido", "Nome do som"},
		"Son renommé « %s »":       {"Sound renamed “%s”", "Sonido renombrado «%s»", "Som renomeado «%s»"},
		"Son renommé « %s » (dans le logiciel seulement : fichier protégé)": {"Sound renamed “%s” (in the app only: the file is protected)", "Sonido renombrado «%s» (solo en el programa: archivo protegido)", "Som renomeado «%s» (só no programa: arquivo protegido)"},
		"LÂCHE ICI POUR SUPPRIMER":           {"DROP HERE TO DELETE", "SUELTA AQUÍ PARA BORRAR", "SOLTE AQUI PARA APAGAR"},
		"RESTAURER %d SON(S)":                {"RESTORE %d SOUND(S)", "RESTAURAR %d SONIDO(S)", "RESTAURAR %d SOM(NS)"},
		"« %s » supprimé de la bibliothèque": {"“%s” removed from the library", "«%s» eliminado de la biblioteca", "«%s» removido da biblioteca"},
		"Glisse un son sur la corbeille : il disparaît du logiciel, et son fichier part dans la Corbeille de l'ordinateur": {"Drag a sound onto the trash: it disappears from the app and its file goes to the computer's Trash", "Arrastra un sonido a la papelera: desaparece del programa y su archivo va a la Papelera del ordenador", "Arraste um som para a lixeira: ele some do programa e o arquivo vai para a Lixeira do computador"},
		"« %s » supprimé (fichier mis dans la Corbeille de l'ordinateur)":                                                  {"“%s” deleted (file moved to the computer's Trash)", "«%s» eliminado (archivo enviado a la Papelera del ordenador)", "«%s» apagado (arquivo enviado para a Lixeira do computador)"},
		"Aucun clavier détecté — branche-le en USB, il apparaît ici tout seul":                                             {"No keyboard found — plug it in over USB, it shows up here by itself", "Ningún teclado detectado — conéctalo por USB, aparecerá aquí solo", "Nenhum teclado detectado — conecte-o por USB, ele aparece aqui sozinho"},
		"Connecté":                                    {"Connected", "Conectado", "Conectado"},
		"Occupé par un autre logiciel":                {"Used by another program", "Ocupado por otro programa", "Ocupado por outro programa"},
		"Joue une note sur ton clavier pour vérifier": {"Play a note on your keyboard to check", "Toca una nota en tu teclado para comprobar", "Toque uma nota no seu teclado para verificar"},
		"Dernière note reçue : %s · force %d":         {"Last note received: %s · velocity %d", "Última nota recibida: %s · fuerza %d", "Última nota recebida: %s · força %d"},
		"Actualiser":                                  {"Refresh", "Actualizar", "Atualizar"},
		"Clavier MIDI désactivé — rallume-le dans Paramètres › Audio":                   {"MIDI keyboard turned off — turn it back on in Settings › Audio", "Teclado MIDI desactivado — vuelve a activarlo en Ajustes › Audio", "Teclado MIDI desativado — ative-o de novo em Ajustes › Áudio"},
		"Aucun clavier MIDI détecté — branche-le, puis « Actualiser MIDI »":             {"No MIDI keyboard found — plug it in, then « Refresh MIDI »", "Ningún teclado MIDI detectado — conéctalo y luego « Actualizar MIDI »", "Nenhum teclado MIDI detectado — conecte-o e depois « Atualizar MIDI »"},
		"Clavier MIDI occupé par un autre logiciel — ferme-le puis « Actualiser MIDI »": {"MIDI keyboard used by another program — close it, then « Refresh MIDI »", "Teclado MIDI ocupado por otro programa — ciérralo y luego « Actualizar MIDI »", "Teclado MIDI ocupado por outro programa — feche-o e depois « Atualizar MIDI »"},
		"Arrondie":                    {"Rounded", "Redonda", "Redonda"},
		"MOLETTE : AUCUN EFFET":       {"WHEEL: NO EFFECT", "RUEDA: SIN EFECTO", "RODA: SEM EFEITO"},
		"MOLETTE : VIBRATO":           {"WHEEL: VIBRATO", "RUEDA: VIBRATO", "RODA: VIBRATO"},
		"MOLETTE : OUVERTURE DU PAD":  {"WHEEL: PAD OPENING", "RUEDA: APERTURA DEL PAD", "RODA: ABERTURA DO PAD"},
		"MOLETTE : VITESSE DU LESLIE": {"WHEEL: LESLIE SPEED", "RUEDA: VELOCIDAD DEL LESLIE", "RODA: VELOCIDADE DO LESLIE"},
		"Taille des écritures":        {"Text size", "Tamaño del texto", "Tamanho do texto"},
		"Normale":                     {"Normal", "Normal", "Normal"},
		"Grande":                      {"Large", "Grande", "Grande"},
		"Très grande":                 {"Extra large", "Muy grande", "Muito grande"},
		"AFTERTOUCH":                  {"AFTERTOUCH", "AFTERTOUCH", "AFTERTOUCH"},
		"Machine à écrire":            {"Typewriter", "Máquina de escribir", "Máquina de escrever"},
		"Machine":                     {"Typewriter", "Máquina", "Máquina"},
		"MME (ancien)":                {"MME (legacy)", "MME (antiguo)", "MME (antigo)"},
		"WASAPI (exclusif)":           {"WASAPI (exclusive)", "WASAPI (exclusivo)", "WASAPI (exclusivo)"},
	} {
		if _, ok := trTable[k]; !ok {
			trTable[k] = [2]string{v[0], v[1]}
		}
		if _, ok := ptTable[k]; !ok {
			ptTable[k] = v[2]
		}
	}
}
