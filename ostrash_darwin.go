package main

import (
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"time"
)

// osTrash met le fichier dans la Corbeille du Mac (récupérable tant qu'on ne la vide pas)
func osTrash(path string) error {
	home, err := os.UserHomeDir()
	if err == nil {
		dir := filepath.Join(home, ".Trash")
		dst := filepath.Join(dir, filepath.Base(path))
		if _, e := os.Lstat(dst); e == nil { // un fichier du même nom est déjà dans la corbeille
			ext := filepath.Ext(path)
			dst = filepath.Join(dir, fmt.Sprintf("%s %s%s", strings.TrimSuffix(filepath.Base(path), ext), time.Now().Format("15.04.05"), ext))
		}
		if os.Rename(path, dst) == nil {
			return nil
		}
	}
	// autre disque (clé USB, disque externe) : le Finder sait où est sa corbeille
	esc := strings.NewReplacer(`\`, `\\`, `"`, `\"`).Replace(path)
	if err := exec.Command("osascript", "-e", `tell application "Finder" to delete (POSIX file "`+esc+`")`).Run(); err != nil {
		return err
	}
	if _, err := os.Stat(path); err == nil {
		return fmt.Errorf("fichier toujours présent")
	}
	return nil
}
