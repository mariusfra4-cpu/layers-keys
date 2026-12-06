package main

import (
	"fmt"
	"testing"
)

// la liste des claviers MIDI reste dans la fenêtre des Paramètres, même avec beaucoup d'appareils et ASIO
func TestEntreeMidiTientDansLaFenetre(t *testing.T) {
	defer func() { look.size = 0 }()
	for _, api := range []string{apiASIO, "wasapi"} {
		for _, k := range []int{1, 4, 9, 20} {
			for _, sz := range []int{0, 2} {
				u, _, _ := newTestUI(t, "")
				u.cfg.Audio.API = api
				look.size = sz
				var names []string
				for i := 0; i < k; i++ {
					names = append(names, fmt.Sprintf("Clavier %d", i+1))
				}
				u.SetMidiDevs(names, nil)
				u.OpenSettings()
				u.setTab = setTabAudio
				c := NewCanvas(WinW, WinH)
				u.Draw(c)
				found := false
				for _, r := range u.regions {
					if r.id == "setmidiin" {
						found = true
						if b := r.r.y + r.r.h; b > setContentBottom() {
							t.Errorf("%s, %d claviers, taille %d : la carte MIDI déborde (%d > %d)", api, k, sz, b, setContentBottom())
						}
					}
				}
				if !found {
					t.Fatalf("bouton Actualiser introuvable")
				}
			}
		}
	}
}
