package main

import "testing"

// Entrée MIDI : liste des claviers, interrupteur retenu, voyant d'activité, dernière note.
func TestEntreeMidi(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	scans := 0
	u.OnRescan = func() { scans++; u.SetMidiDevs([]string{"Yamaha MODX", "Roland A-49"}, []bool{false, true}) }
	u.SetMidiDevs([]string{"Yamaha MODX", "Roland A-49"}, []bool{false, true})
	if len(u.midiDevs) != 2 || !u.midiDevs[1].Busy || u.midiDevs[0].Off {
		t.Fatalf("liste : %+v", u.midiDevs)
	}
	u.midiToggle("Yamaha MODX")
	if !u.MidiOff("Yamaha MODX") || !u.midiDevs[0].Off || scans != 1 {
		t.Fatalf("désactivation : %+v scans=%d", u.midiDevs, scans)
	}
	u.midiToggle("Yamaha MODX")
	if u.MidiOff("Yamaha MODX") || u.midiDevs[0].Off {
		t.Fatal("réactivation")
	}
	u.MidiFrom(0, 0x90|60<<8|96<<16)
	if !u.midiActive(0) || u.midiActive(1) {
		t.Fatal("voyant d'activité")
	}
	if l := u.midiLast; l>>8&0x7F != 60 || l&0x7F != 96 {
		t.Fatalf("dernière note : %x", l)
	}
	u.MidiFrom(0, 0x80|60<<8)
	u.OpenSettings()
	u.setTab = setTabAudio
	c := NewCanvas(WinW, WinH)
	u.Draw(c)
	found := false
	for _, tx := range c.AllTexts {
		if tx.S == "Yamaha MODX" {
			found = true
		}
	}
	if !found {
		t.Fatal("le clavier n'apparaît pas dans Paramètres › Audio")
	}
}
