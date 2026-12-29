//go:build !windows

package main

import (
	"encoding/hex"
	"fmt"
	"os"
	"path/filepath"
)

const testMode = true

func fatal(err error)         { fmt.Fprintln(os.Stderr, err); os.Exit(1) }
func documents() string       { h, _ := os.UserHomeDir(); return h }
func reveal(string)           {}
func setMidiOut(string) error { return nil }
func setFullscreen(bool)      {}
func hasWindow() bool         { return false }
func focusWindow()            {}
func evalWindow(string)       {}
func runMidi(a *app) {
	a.setMidi(midiState{In: []string{"Clavier test"}, Busy: []string{}, Outs: []string{}})
}
func runWindow(url, dir string) { fmt.Println(url); select {} }

// ici, seulement pour les essais : le vrai logiciel est la version Windows
func openLicence(dir string) *licence {
	l := newLicence("essai", []string{filepath.Join(dir, "licence")})
	if h, err := hex.DecodeString(os.Getenv("JBCP_PUB")); err == nil && len(h) == 32 {
		l.pub = h
	} else {
		l.ok = true
	}
	return l
}
