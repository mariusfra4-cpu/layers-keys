//go:build !windows

package main

import (
	"fmt"
	"os"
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
