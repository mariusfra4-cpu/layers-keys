package main

// Diagnostic : pendant l'utilisation, on note dans le journal (jamais depuis le thread audio) les moments où le
// calcul du son a failli être en retard, avec la mémoire utilisée et les chargements en cours.
// Il n'y a que des chiffres techniques. Le journal est celui de lklog (voir lklog.go).

import (
	"runtime/metrics"
	"sync"
	"sync/atomic"
	"time"
)

var diagOnce sync.Once
var loadsNow int32

// blocages de l'écran : le plus long écart entre deux images (ms), noté sans écrire depuis l'écran
var uiStallMax, uiDrawMs int64

func startDiag(e *Engine) {
	diagOnce.Do(func() {
		go func() {
			var lastGC uint32
			for {
				time.Sleep(2 * time.Second)
				n := atomic.SwapInt64(&e.slowN, 0)
				mx := atomic.SwapUint64(&e.slowMax, 0)
				if un := atomic.SwapInt64(&e.underN, 0); un > 0 {
					lklog("diagnostic : la carte son a manqué de son %d fois en 2 s (coupure)", un)
				}
				if st := atomic.SwapInt64(&uiStallMax, 0); st > 0 {
					lklog("diagnostic : écran bloqué %d ms (dernier dessin %d ms)", st, atomic.LoadInt64(&uiDrawMs))
				}
				if n == 0 {
					continue
				}
				// runtime/metrics ne fige pas le programme (ReadMemStats le fige, son compris)
				ms := []metrics.Sample{{Name: "/memory/classes/heap/objects:bytes"}, {Name: "/gc/cycles/total:gc-cycles"}}
				metrics.Read(ms)
				heap, ngc := ms[0].Value.Uint64(), uint32(ms[1].Value.Uint64())
				lklog("diagnostic : %d bloc(s) audio lent(s) en 2 s, le pire à %d %% du temps disponible · chargements en cours : %d · mémoire du programme %d Mo · nettoyages mémoire +%d",
					n, mx/10, atomic.LoadInt32(&loadsNow), heap>>20, ngc-lastGC)
				lastGC = ngc
			}
		}()
	})
}
