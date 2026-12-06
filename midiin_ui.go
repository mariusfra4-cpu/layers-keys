package main

// Paramètres › Audio › ENTRÉE MIDI : les claviers branchés, leur état, une lumière quand ils jouent,
// et un interrupteur pour ignorer un appareil.

import (
	"fmt"
	"sync/atomic"
	"time"
)

const midiMaxDev = 32

type midiDev struct {
	Name string
	Busy bool // ouvert par un autre logiciel
	Off  bool // désactivé par le musicien
}

// MidiFrom : message du clavier n° dev (thread MIDI) : on note l'activité, puis la note part vers le moteur
func (u *UI) MidiFrom(dev int, msg uint32) {
	if msg&0xF0 == 0x90 && msg>>16&0x7F > 0 {
		if dev >= 0 && dev < midiMaxDev {
			atomic.StoreInt64(&u.midiAct[dev], time.Now().UnixNano())
		}
		atomic.StoreInt32(&u.midiLast, int32(1<<16|(msg>>8&0x7F)<<8|(msg>>16&0x7F)))
	}
	u.MidiFast(msg)
}

// SetMidiDevs : la liste des claviers trouvés (appelé par Windows / Mac après chaque recherche)
func (u *UI) SetMidiDevs(names []string, busy []bool) {
	devs := make([]midiDev, len(names))
	for i, n := range names {
		devs[i] = midiDev{Name: n, Busy: i < len(busy) && busy[i], Off: u.MidiOff(n)}
	}
	u.midiDevs, u.midiDevsSet = devs, true
	u.host.Invalidate()
}

// MidiOff : ce clavier a-t-il été désactivé par le musicien ?
func (u *UI) MidiOff(name string) bool {
	for _, n := range u.cfg.MidiOff {
		if n == name {
			return true
		}
	}
	return false
}

func (u *UI) midiActive(i int) bool {
	if i < 0 || i >= midiMaxDev {
		return false
	}
	t := atomic.LoadInt64(&u.midiAct[i])
	return t != 0 && time.Since(time.Unix(0, t)) < 180*time.Millisecond
}

// midiTick : Paramètres › Audio ouverts et un clavier joue : on rafraîchit la lumière et la dernière note
func (u *UI) midiTick() {
	if u.ov == nil || !u.ov.settings || u.setTab != setTabAudio {
		return
	}
	last := atomic.LoadInt32(&u.midiLast)
	busy := last != u.midiShown
	for i := range u.midiDevs {
		if i < midiMaxDev && atomic.LoadInt64(&u.midiAct[i]) != 0 && time.Since(time.Unix(0, atomic.LoadInt64(&u.midiAct[i]))) < 400*time.Millisecond {
			busy = true
		}
	}
	u.midiShown = last
	if busy {
		u.host.Invalidate()
	}
}

func (u *UI) setMidiInSection(s *setRow) {
	c := s.c
	if !u.midiDevsSet { // Android, plugin : les claviers sont gérés ailleurs
		return
	}
	s.section("ENTRÉE MIDI")
	devs := u.midiDevs
	// la carte tient toujours dans la fenêtre : lignes resserrées, puis défilement à la molette
	room := setContentBottom() - s.y - 44 - 6
	lineH := 40
	n := len(devs)
	if n*lineH > room {
		lineH = maxi(32, mini(40, room/maxi(n, 1)))
	}
	if vis := maxi(room/lineH, 1); n > vis {
		n = vis
	}
	first := clamp(u.midiScroll, 0, maxi(len(devs)-n, 0))
	u.midiScroll = first
	boxH := maxi(n, 1)*lineH + 44
	x, y, w := s.x, s.y, s.w
	if len(devs) > n {
		u.reg(region{r: rect{x, y, w, n * lineH}, id: "midiinlist", wheel: func(d int) {
			if d > 0 {
				u.midiScroll--
			} else if d < 0 {
				u.midiScroll++
			}
			u.host.Invalidate()
		}})
		// petite barre de défilement à droite de la liste
		th := n * lineH * n / len(devs)
		ty := y + (n*lineH-th)*first/maxi(len(devs)-n, 1)
		c.RRect(float64(x+w-8), float64(y+6), 3, float64(n*lineH-12), 1.5, 0x26344d, 1)
		c.RRect(float64(x+w-8), float64(ty+6), 3, float64(maxi(th-12, 10)), 1.5, colGold, 0.8)
	}
	c.RRect(float64(x), float64(y), float64(w), float64(boxH), 10, 0x0a101a, 0.9)
	c.RRectStroke(float64(x), float64(y), float64(w), float64(boxH), 10, 1, 0x26344d, 1)
	if len(devs) == 0 {
		c.Text(x+18, y, w-36, lineH, T("Aucun clavier détecté — branche-le en USB, il apparaît ici tout seul"), fontSm, colText2, 0)
	}
	for k, d := range devs[first : first+n] {
		i, d := first+k, d
		ly := y + k*lineH
		cy := float64(ly + lineH/2)
		if k > 0 {
			c.Rect(x+14, ly, w-28, 1, colLine, 0.7)
		}
		dot, st, stc := uint32(colGreen), T("Connecté"), uint32(colGreen)
		switch {
		case d.Off:
			dot, st, stc = 0x5a6578, T("Désactivé"), colText2
		case d.Busy:
			dot, st, stc = 0xe39456, T("Occupé par un autre logiciel"), 0xe39456
		}
		c.GlowCircle(float64(x+22), cy, 4, 6, dot, 0.35)
		c.Circle(float64(x+22), cy, 4.5, dot, 1)
		drawSetIcon(c, setTabJeu, float64(x+48), cy, colText2)
		c.TextRaw(x+68, ly+lineH/2-17, w-330, 20, d.Name, fontMdB, colText, 0)
		c.Text(x+68, ly+lineH/2+2, w-330, 14, st, fontXs, stc, 0)
		// lumière d'activité : s'allume quand une note arrive de ce clavier
		act := !d.Off && !d.Busy && u.midiActive(i)
		lx := float64(x + w - 150)
		if act {
			c.GlowCircle(lx, cy, 5, 9, colGold, 0.6)
			c.Circle(lx, cy, 5, colGoldHi, 1)
		} else {
			c.Ring(lx, cy, 5, 1.4, 0x3a4862, 1)
		}
		c.Text(int(lx)+10, ly, 50, lineH, "MIDI", fontXs, colText2, 0)
		// interrupteur
		sw := rect{x + w - 74, ly + lineH/2 - 12, 48, 24}
		on := !d.Off
		bg := uint32(0x26344d)
		if on {
			bg = colGold
		}
		al := 1.0
		if d.Busy { // occupé : l'interrupteur est grisé
			bg, al = 0x26344d, 0.45
		}
		c.RRect(float64(sw.x), float64(sw.y), float64(sw.w), float64(sw.h), 12, bg, al)
		kx := float64(sw.x + 12)
		if on {
			kx = float64(sw.x + sw.w - 12)
		}
		c.Circle(kx, float64(sw.y+12), 9, 0xf3f5f9, al)
		if !d.Busy {
			u.reg(region{r: sw, id: fmt.Sprintf("midion%d", i), down: func(int, int) { u.midiToggle(d.Name) }})
		}
	}
	// bas de la carte : dernière note reçue + actualiser
	by := y + maxi(n, 1)*lineH
	c.Rect(x+14, by, w-28, 1, colLine, 0.7)
	last := T("Joue une note sur ton clavier pour vérifier")
	if l := atomic.LoadInt32(&u.midiLast); l != 0 {
		last = Tf("Dernière note reçue : %s · force %d", u.noteName(int(l>>8&0x7F)), int(l&0x7F))
	}
	c.Text(x+18, by, w-200, 44, last, fontSm, colText2, 0)
	s.y = by
	s.btn("setmidiin", by+22, x+w-12, "Actualiser", false, func() {
		if u.OnRescan != nil {
			u.OnRescan()
		}
	})
	s.y = y + boxH + 6
}

// midiToggle : active / désactive un clavier (son nom est retenu dans les réglages)
func (u *UI) midiToggle(name string) {
	var off []string
	for _, n := range u.cfg.MidiOff {
		if n != name {
			off = append(off, n)
		}
	}
	if !u.MidiOff(name) {
		off = append(off, name)
	}
	u.cfg.MidiOff = off
	u.dirty = true // réglage du logiciel
	if u.OnRescan != nil {
		u.OnRescan() // le clavier est fermé (ou rouvert) tout de suite
	} else {
		for i := range u.midiDevs {
			u.midiDevs[i].Off = u.MidiOff(u.midiDevs[i].Name)
		}
	}
	u.host.Invalidate()
}
