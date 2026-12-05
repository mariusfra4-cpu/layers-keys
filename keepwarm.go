package main

// Garder les sons chargés en mémoire vive.
// Les SoundFonts sont lus par projection mémoire : si le PC manque de mémoire (beaucoup de sons, navigateur
// ouvert…), le système peut « oublier » des morceaux de son et les relire sur le disque au moment où la note
// est jouée — c'est là que ça craque. Toutes les 2 secondes, une tâche de fond repasse sur chaque son chargé
// (un point par page de 4 Ko : quelques millisecondes) pour que le système les garde prêts.

import (
	"sync/atomic"
	"time"
)

const warmEvery = 2 * time.Second

var warmSink int32

func (u *UI) keepWarmTick() {
	now := time.Now()
	if now.Sub(u.warmLast) < warmEvery || !atomic.CompareAndSwapInt32(&u.warmBusy, 0, 1) {
		return
	}
	u.warmLast = now
	var regs []*Region
	for i := 0; i < nCh; i++ {
		src, _, _ := u.eng.ChInfo(i)
		if ss, ok := src.(*sampleSource); ok {
			regs = append(regs, ss.regions...)
		}
	}
	if len(regs) == 0 {
		atomic.StoreInt32(&u.warmBusy, 0)
		return
	}
	go func() {
		defer atomic.StoreInt32(&u.warmBusy, 0)
		defer func() { recover() }()
		warmRegions(regs)
	}()
}

func warmRegions(regs []*Region) {
	var sink int16
	seen := map[*int16]bool{}
	pages := 0
	for _, r := range regs {
		if len(r.Data) == 0 || seen[&r.Data[0]] {
			continue
		}
		seen[&r.Data[0]] = true
		for i := 0; i < len(r.Data); i += 2048 { // 4096 octets = une page
			sink += r.Data[i]
			pages++
			if pages%4096 == 0 { // toutes les 16 Mo : courte pause, le son passe toujours en premier
				time.Sleep(time.Millisecond)
			}
		}
	}
	atomic.StoreInt32(&warmSink, int32(sink))
}
