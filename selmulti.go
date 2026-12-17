package main

import (
	"fmt"
	"strings"
)

// Sélection de plusieurs pistes à la souris : un clic sur une piste l'allume, un deuxième clic l'éteint.
// u.sel est la dernière piste allumée (le panneau de droite montre ses réglages) ; u.multi garde les autres.
// La molette de modulation et les réglages MIDI Learn « de la piste sélectionnée » agissent sur toutes.

// isSel : la piste fait partie de la sélection
func (u *UI) isSel(i int) bool { return i == u.sel || (i >= 0 && i < nCh && u.multi[i]) }

// selCount : nombre de pistes sélectionnées (au moins une)
func (u *UI) selCount() int {
	n := 0
	for i := 0; i < nCh; i++ {
		if u.isSel(i) {
			n++
		}
	}
	return n
}

// selTracks : les pistes sélectionnées, dans l'ordre
func (u *UI) selTracks() []int {
	var t []int
	for i := 0; i < nCh; i++ {
		if u.isSel(i) {
			t = append(t, i)
		}
	}
	return t
}

// selMask : un bit par piste sélectionnée (pour le moteur audio)
func (u *UI) selMask() int32 {
	var m int32
	for _, i := range u.selTracks() {
		m |= 1 << uint(i)
	}
	return m
}

// selectOnly : une seule piste sélectionnée
func (u *UI) selectOnly(i int) {
	u.sel = i
	u.multi = [nCh]bool{}
}

// addTrack : allume la piste (sans éteindre les autres) et montre ses réglages
func (u *UI) addTrack(i int) {
	if i == u.sel {
		return
	}
	u.multi[u.sel] = true
	u.multi[i] = false
	u.sel = i
}

// toggleTrack : clic sur une piste : allumée → éteinte, éteinte → allumée.
// La dernière piste allumée reste sélectionnée (le panneau de droite a toujours une piste à montrer).
func (u *UI) toggleTrack(i int) {
	if !u.isSel(i) {
		u.addTrack(i)
		return
	}
	if u.selCount() <= 1 {
		return
	}
	u.multi[i] = false
	if u.sel == i { // le panneau passe à une autre piste encore allumée
		for _, j := range u.selTracks() {
			if j != i {
				u.sel = j
				break
			}
		}
		u.multi[u.sel] = false
	}
}

// selToggleID : zones d'une piste où un clic allume / éteint la piste (le fond et le nom)
func selToggleID(id string) bool {
	return strings.HasPrefix(id, "row") || strings.HasPrefix(id, "name")
}

// selListText : « 2 · 3 · 5 » pour l'écran de la molette
func (u *UI) selListText() string {
	var p []string
	for _, i := range u.selTracks() {
		p = append(p, fmt.Sprint(i+1))
	}
	return strings.Join(p, " · ")
}
