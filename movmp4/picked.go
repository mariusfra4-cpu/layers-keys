package main

import "unicode/utf16"

// splitPicked lit la réponse de la boîte « Ouvrir » : un chemin complet,
// ou bien un dossier suivi des noms des fichiers choisis.
func splitPicked(buf []uint16) []string {
	var parts []string
	for start, i := 0, 0; i < len(buf); i++ {
		if buf[i] == 0 {
			if i == start {
				break
			}
			parts = append(parts, string(utf16.Decode(buf[start:i])))
			start = i + 1
		}
	}
	if len(parts) < 2 {
		return parts
	}
	dir := parts[0]
	if dir[len(dir)-1] != '\\' {
		dir += `\`
	}
	for i := range parts[1:] {
		parts[i+1] = dir + parts[i+1]
	}
	return parts[1:]
}
