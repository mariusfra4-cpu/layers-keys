//go:build !windows && !darwin

package main

import "os"

// osTrash : pas de corbeille système ici, le fichier est effacé
func osTrash(path string) error { return os.Remove(path) }
