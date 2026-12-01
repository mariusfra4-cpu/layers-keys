package main

import (
	"math"
	"path/filepath"
	"testing"
)

// HOLD verrouillé : l'accord joué reste, les notes suivantes ne passent plus sur la piste
func TestHoldLock(t *testing.T) {
	e := eng(iPad, iPad)
	e.SetHold(0, true)
	// accord construit en gardant des touches appuyées : tout passe
	e.NoteOn(53, 100, 1)
	e.NoteOn(57, 100, 2)
	e.NoteOff(1)
	e.NoteOn(60, 100, 3) // une touche reste appuyée (57) : on peut encore ajouter
	e.NoteOn(64, 100, 4)
	if e.HoldChord(0) != nil {
		t.Fatal("verrouillé trop tôt")
	}
	e.NoteOff(2)
	e.NoteOff(3)
	e.NoteOff(4)
	got := e.HoldChord(0)
	if len(got) != 4 {
		t.Fatalf("accord gardé : %v", got)
	}
	n0 := 0
	for _, v := range e.voices {
		if v.base().ch == e.ch[0] {
			n0++
		}
	}
	e.NoteOn(67, 100, 5) // nouvelle note : refusée sur la piste 0, jouée sur la piste 1
	n1 := 0
	for _, v := range e.voices {
		if v.base().ch == e.ch[0] {
			n1++
		}
	}
	if n1 != n0 {
		t.Fatalf("une note est passée sur la piste verrouillée (%d → %d voix)", n0, n1)
	}
	if len(e.HoldChord(0)) != 4 {
		t.Fatal("l'accord a changé")
	}
	e.NoteOff(5)
	// éteindre HOLD : la piste se libère
	e.SetHold(0, false)
	if e.HoldChord(0) != nil {
		t.Fatal("toujours verrouillé")
	}
	e.SetHold(0, true)
	e.NoteOn(62, 100, 6)
	ok := false
	for _, v := range e.voices {
		if b := v.base(); b.ch == e.ch[0] && b.note == 62 && b.keyDown {
			ok = true
		}
	}
	if !ok {
		t.Fatal("après HOLD rallumé, la note ne passe pas")
	}
}

// volume « à midi » : 0 dB au milieu, +10 dB à droite, silence à gauche, aller-retour stable
func TestVolumeMidi(t *testing.T) {
	if volToPos(0) != 0.5 || posToVol(0.5) != 0 {
		t.Fatal("0 dB pas au milieu")
	}
	if posToVol(1) != 10 || posToVol(0) != -60 {
		t.Fatalf("bornes : %v %v", posToVol(1), posToVol(0))
	}
	for db := -60.0; db <= 10; db += 0.5 {
		if back := posToVol(volToPos(db)); math.Abs(back-db) > 0.5 {
			t.Fatalf("%v dB → %v", db, back)
		}
	}
	prev := -1000.0
	for p := 0.0; p <= 1.0001; p += 0.01 {
		v := posToVol(p)
		if v < prev {
			t.Fatalf("pas monotone à %v", p)
		}
		prev = v
	}
}

// clic droit : petit menu à la souris, choix du CC, étiquette « CC n »
func TestRightClickCC(t *testing.T) {
	u, _, _ := newTestUI(t, filepath.Join(t.TempDir(), "c.json"))
	drawUI(u)
	r := u.find("vol1")
	if r == nil {
		t.Fatal("pas de volume piste 2")
	}
	x, y := centre(r.r)
	u.MouseMove(x, y, false)
	u.RightDown(x, y)
	if u.ov == nil || !u.ov.pop || len(u.ov.items) != 3 {
		t.Fatalf("menu : %+v", u.ov)
	}
	drawUI(u)
	u.overlayChoose(2) // Choisir le CC…
	if u.ov == nil || !u.ov.pop {
		t.Fatal("pas de liste de CC")
	}
	for k, it := range u.ov.items {
		if it.text == Tf("CC %d · %s", 74, ccName(74)) {
			u.overlayChoose(k)
		}
	}
	if u.learnCCOf("vol1") != 74 {
		t.Fatalf("CC : %d", u.learnCCOf("vol1"))
	}
	u.learnMidi(74, 127)
	if v := u.eng.ch[1].Vol; v != 10 {
		t.Fatalf("CC 74 à fond → %v dB", v)
	}
	u.learnMidi(74, 64)
	if v := u.eng.ch[1].Vol; math.Abs(v) > 0.5 {
		t.Fatalf("CC 74 au milieu → %v dB", v)
	}
	// un CC du logiciel choisi exprès est consommé
	u.learnSet("vol1", 7)
	if !u.learnMidi(7, 100) {
		t.Fatal("CC 7 associé non consommé")
	}
	// menu : « Oublier » apparaît
	drawUI(u)
	u.RightDown(x, y)
	if len(u.ov.items) != 4 {
		t.Fatal("pas d'« Oublier »")
	}
	u.overlayChoose(3)
	if u.learnCCOf("vol1") >= 0 {
		t.Fatal("pas oublié")
	}
}
