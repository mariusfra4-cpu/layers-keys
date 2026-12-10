package main

// Volume MIDI (CC7) et expression (CC11) : seulement depuis les canaux qui jouent des notes.
//
// Un clavier pro (workstation, plusieurs ports MIDI) envoie souvent « volume 0 » sur des canaux qu'il n'utilise pas
// (parties coupées, port de contrôle…). Avant, n'importe lequel de ces messages réglait le volume général : Layers Keys
// devenait muet alors que les notes arrivaient et que tout « signalait ». Maintenant, un CC7 / CC11 ne compte que
// s'il vient d'un canal qui a joué des notes ; si plusieurs canaux jouent, le plus fort l'emporte.

import "sync"

type midiVol struct {
	mu    sync.Mutex
	set   bool
	notes uint16      // canaux (bits 0-15) qui ont joué au moins une note
	cc7   [16]float64 // volume reçu par canal (0..1)
	cc11  [16]float64 // expression reçue par canal (0..1)
}

func (m *midiVol) init() {
	if !m.set {
		for i := range m.cc7 {
			m.cc7[i], m.cc11[i] = 1, 1
		}
		m.set = true
	}
}

// gain effectif : le plus fort des canaux qui jouent (1 si aucun canal n'a encore joué)
func (m *midiVol) gain() float64 {
	if m.notes == 0 {
		return 1
	}
	g := 0.0
	for c := 0; c < 16; c++ {
		if m.notes&(1<<c) != 0 {
			if v := m.cc7[c] * m.cc11[c]; v > g {
				g = v
			}
		}
	}
	return g
}

// note : un canal joue une note ; renvoie vrai si le gain a changé
func (m *midiVol) note(ch int) (float64, bool) {
	m.mu.Lock()
	defer m.mu.Unlock()
	m.init()
	if m.notes&(1<<ch) != 0 {
		return 0, false
	}
	before := m.gain()
	m.notes |= 1 << ch
	g := m.gain()
	return g, g != before
}

// control : CC7 / CC11 reçu sur le canal ch ; renvoie le nouveau gain et s'il faut l'appliquer
func (m *midiVol) control(ch, cc, val int) (float64, bool) {
	m.mu.Lock()
	defer m.mu.Unlock()
	m.init()
	v := float64(val) / 127
	if cc == 7 {
		m.cc7[ch] = v
	} else {
		m.cc11[ch] = v
	}
	if m.notes&(1<<ch) == 0 {
		lklog("MIDI : CC%d = %d sur le canal %d ignoré (ce canal ne joue pas de notes)", cc, val, ch+1)
		return 0, false
	}
	return m.gain(), true
}

// applique le gain au moteur (porté par CC7 ; CC11 reste à fond)
func (u *UI) applyMidiVol(g float64) {
	u.eng.Control(7, int(g*127+0.5))
	u.eng.Control(11, 127)
}
