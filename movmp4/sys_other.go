//go:build !windows

package main

import (
	"fmt"
	"os"
	"os/exec"
)

// Version de développement : sert seulement à tester sous Linux.
func hide(*exec.Cmd)          {}
func pickFiles() []string     { return []string{os.Getenv("MOVMP4_PICK")} }
func reveal(string)           {}
func fatal(s string)          { fmt.Fprintln(os.Stderr, s) }
func openWindow(string) error { return nil }
