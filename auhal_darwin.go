//go:build darwin && !vst3 && !au

package main

// Sortie audio du Mac par l'unité AUHAL de CoreAudio : le même chemin que Logic, MainStage et les autres logiciels
// de musique (là où le plugin Layers Keys sonne). Elle parle directement à la carte son choisie, à sa fréquence à
// elle, sans passer par la file audio (AudioQueue) qui, sur certains Mac, réclame le son sans jamais le jouer.
//
// Le fil audio du Mac ne fait que copier un petit réservoir ; le son est calculé à côté par le moteur, juste à temps.

import (
	"errors"
	"fmt"
	"runtime"
	"sync"
	"sync/atomic"
	"time"
	"unsafe"

	"github.com/ebitengine/purego"
)

const (
	halTypeOutput    = 0x61756f75 // 'auou'
	halSubHAL        = 0x6168616c // 'ahal'
	halManufApple    = 0x6170706c // 'appl'
	halPropCurDevice = 2000       // kAudioOutputUnitProperty_CurrentDevice
	halPropFormat    = 8          // kAudioUnitProperty_StreamFormat
	halPropCallback  = 23         // kAudioUnitProperty_SetRenderCallback
	halPropMaxFrames = 14         // kAudioUnitProperty_MaximumFramesPerSlice
	halScopeGlobal   = 0
	halScopeInput    = 1
	aoNominalRate    = 0x6e737274 // 'nsrt'
	aoBufferFrames   = 0x6673697a // 'fsiz'
)

type halCompDesc struct{ typ, sub, manuf, flags, mask uint32 }

type halASBD struct {
	rate                                             float64
	formatID, flags, bytesPerPacket, framesPerPacket uint32
	bytesPerFrame, channels, bits, reserved          uint32
}

type halCallbackStruct struct{ proc, refCon uintptr }

var (
	halOnce      sync.Once
	halOK        bool
	halFind      func(after uintptr, d *halCompDesc) uintptr
	halNew       func(comp uintptr, unit *uintptr) int32
	halDispose   func(unit uintptr) int32
	halSetProp   func(unit uintptr, id, scope, elem uint32, data unsafe.Pointer, size uint32) int32
	halInit      func(unit uintptr) int32
	halUninit    func(unit uintptr) int32
	halStart     func(unit uintptr) int32
	halStop      func(unit uintptr) int32
	caSetData    func(obj uint32, a *aoAddr, qs uint32, q unsafe.Pointer, size uint32, data unsafe.Pointer) int32
	halRenderPtr uintptr
	halCur       atomic.Pointer[halOut] // la sortie qui joue (le fil audio du Mac lit celle-ci)
)

func halLoad() bool {
	halOnce.Do(func() {
		if !caInit() {
			return
		}
		tb, err := purego.Dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", purego.RTLD_LAZY|purego.RTLD_GLOBAL)
		if err != nil {
			lklog("AUHAL : AudioToolbox indisponible : %v", err)
			return
		}
		ca, err := purego.Dlopen("/System/Library/Frameworks/CoreAudio.framework/CoreAudio", purego.RTLD_LAZY|purego.RTLD_GLOBAL)
		if err != nil {
			return
		}
		purego.RegisterLibFunc(&halFind, tb, "AudioComponentFindNext")
		purego.RegisterLibFunc(&halNew, tb, "AudioComponentInstanceNew")
		purego.RegisterLibFunc(&halDispose, tb, "AudioComponentInstanceDispose")
		purego.RegisterLibFunc(&halSetProp, tb, "AudioUnitSetProperty")
		purego.RegisterLibFunc(&halInit, tb, "AudioUnitInitialize")
		purego.RegisterLibFunc(&halUninit, tb, "AudioUnitUninitialize")
		purego.RegisterLibFunc(&halStart, tb, "AudioOutputUnitStart")
		purego.RegisterLibFunc(&halStop, tb, "AudioOutputUnitStop")
		purego.RegisterLibFunc(&caSetData, ca, "AudioObjectSetPropertyData")
		halRenderPtr = purego.NewCallback(halRender)
		halOK = true
	})
	return halOK
}

// réservoir de son (stéréo entrelacé) entre le moteur et le fil audio du Mac
const halRingFrames = 16384

type halOut struct {
	e       *Engine
	unit    uintptr
	rate    int
	target  int // images d'avance gardées dans le réservoir
	ring    [halRingFrames * 2]float32
	wr, rd  atomic.Uint64 // en images
	kick    chan struct{}
	stop    chan struct{}
	done    chan struct{}
	under   atomic.Int64 // images manquantes (le moteur n'a pas suivi)
	info    string
	closeMu sync.Once
}

// appelé par le fil audio du Mac : copie le réservoir dans la carte son
func halRender(refCon, flags, ts, bus, frames uintptr, ioData unsafe.Pointer) uintptr {
	h := halCur.Load()
	n := int(uint32(frames))
	if ioData == nil {
		return 0
	}
	nb := *(*uint32)(ioData)
	if nb == 0 {
		return 0
	}
	// AudioBufferList : mNumberBuffers (4 octets + 4 d'alignement) puis AudioBuffer {canaux, taille, données}
	bsize := (*uint32)(unsafe.Add(ioData, 12))
	data := *(*unsafe.Pointer)(unsafe.Add(ioData, 16))
	if data == nil {
		return 0
	}
	max := int(*bsize) / 8
	if n > max {
		n = max
	}
	out := unsafe.Slice((*float32)(data), n*2)
	if h == nil {
		for i := range out {
			out[i] = 0
		}
		return 0
	}
	rd, wr := h.rd.Load(), h.wr.Load()
	avail := int(wr - rd)
	k := n
	if k > avail {
		k = avail
	}
	for i := 0; i < k; i++ {
		j := int((rd+uint64(i))%halRingFrames) * 2
		out[2*i], out[2*i+1] = h.ring[j], h.ring[j+1]
	}
	for i := 2 * k; i < len(out); i++ {
		out[i] = 0
	}
	if k < n {
		h.under.Add(int64(n - k))
	}
	h.rd.Store(rd + uint64(k))
	select {
	case h.kick <- struct{}{}:
	default:
	}
	return 0
}

// le moteur calcule le son à l'avance, par petits blocs, pour garder le réservoir plein juste ce qu'il faut
func (h *halOut) produce() {
	defer close(h.done)
	runtime.LockOSThread()
	const blk = 64
	l, r := make([]float32, blk), make([]float32, blk)
	lastUnder := int64(0)
	for {
		// la carte a manqué de son : on garde un peu plus d'avance (jusqu'à ≈ 85 ms à 48 kHz)
		if u := h.under.Load(); u > lastUnder {
			lastUnder = u
			if h.target < 4096 {
				h.target = h.target * 3 / 2
				if h.target > 4096 {
					h.target = 4096
				}
				lklog("AUHAL : le son a manqué, avance portée à %d images", h.target)
			}
		}
		for int(h.wr.Load()-h.rd.Load()) < h.target {
			h.e.RenderF(l, r)
			wr := h.wr.Load()
			for i := 0; i < blk; i++ {
				j := int((wr+uint64(i))%halRingFrames) * 2
				h.ring[j], h.ring[j+1] = l[i], r[i]
			}
			h.wr.Store(wr + blk)
		}
		select {
		case <-h.stop:
			return
		case <-h.kick:
		case <-time.After(20 * time.Millisecond):
		}
	}
}

func (h *halOut) Close() {
	h.closeMu.Do(func() {
		halStop(h.unit)
		halCur.CompareAndSwap(h, nil)
		halUninit(h.unit)
		halDispose(h.unit)
		close(h.stop)
		<-h.done
	})
}
func (h *halOut) Info() string { return h.info }
func (h *halOut) Panel()       {}

func macDeviceID(uid string) uint32 {
	for _, d := range macOutputDevices() {
		if d.uid == uid {
			return d.id
		}
	}
	return 0
}

func macDeviceRate(id uint32) int {
	a := aoAddr{aoNominalRate, aoGlobal, 0}
	var r float64
	size := uint32(8)
	if caGetData(id, &a, 0, nil, &size, unsafe.Pointer(&r)) != 0 || r < 8000 || r > 384000 {
		return 0
	}
	return int(r + 0.5)
}

// ouvre la carte son (uid) par AUHAL. frames = taille du tampon de la carte (images).
func openHAL(e *Engine, uid, label string, frames int) (*halOut, error) {
	if !halLoad() {
		return nil, errors.New("AUHAL indisponible")
	}
	id := macDeviceID(uid)
	if id == 0 {
		return nil, fmt.Errorf("carte son introuvable (uid %s)", uid)
	}
	rate := macDeviceRate(id)
	if rate == 0 {
		rate = 48000
	}
	d := halCompDesc{typ: halTypeOutput, sub: halSubHAL, manuf: halManufApple}
	comp := halFind(0, &d)
	if comp == 0 {
		return nil, errors.New("AUHAL introuvable")
	}
	var unit uintptr
	if st := halNew(comp, &unit); st != 0 || unit == 0 {
		return nil, fmt.Errorf("AUHAL : création refusée (%d)", st)
	}
	fail := func(what string, st int32) (*halOut, error) {
		halDispose(unit)
		return nil, fmt.Errorf("AUHAL : %s refusé (%d)", what, st)
	}
	if st := halSetProp(unit, halPropCurDevice, halScopeGlobal, 0, unsafe.Pointer(&id), 4); st != 0 {
		return fail("choix de la carte", st)
	}
	// taille du tampon de la carte (n'empêche rien si la carte refuse)
	fs := uint32(frames)
	fa := aoAddr{aoBufferFrames, aoGlobal, 0}
	if st := caSetData(id, &fa, 0, nil, 4, unsafe.Pointer(&fs)); st != 0 {
		lklog("AUHAL : tampon de %d images refusé par la carte (%d), on garde le sien", frames, st)
	}
	f := halASBD{rate: float64(rate), formatID: 0x6c70636d /* 'lpcm' */, flags: 1 | 8, /* float, packed */
		bytesPerPacket: 8, framesPerPacket: 1, bytesPerFrame: 8, channels: 2, bits: 32}
	if st := halSetProp(unit, halPropFormat, halScopeInput, 0, unsafe.Pointer(&f), uint32(unsafe.Sizeof(f))); st != 0 {
		return fail("format", st)
	}
	mf := uint32(4096)
	halSetProp(unit, halPropMaxFrames, halScopeGlobal, 0, unsafe.Pointer(&mf), 4)
	cb := halCallbackStruct{proc: halRenderPtr}
	if st := halSetProp(unit, halPropCallback, halScopeInput, 0, unsafe.Pointer(&cb), uint32(unsafe.Sizeof(cb))); st != 0 {
		return fail("rappel audio", st)
	}
	if st := halInit(unit); st != 0 {
		return fail("initialisation", st)
	}
	e.SetSampleRate(rate)
	target := 2 * frames
	if target < 384 {
		target = 384
	}
	h := &halOut{e: e, unit: unit, rate: rate, target: target,
		kick: make(chan struct{}, 1), stop: make(chan struct{}), done: make(chan struct{})}
	go h.produce()
	halCur.Store(h)
	if st := halStart(unit); st != 0 {
		halCur.CompareAndSwap(h, nil)
		close(h.stop)
		<-h.done
		halUninit(unit)
		halDispose(unit)
		return nil, fmt.Errorf("AUHAL : démarrage refusé (%d)", st)
	}
	h.info = fmt.Sprintf("CoreAudio · %s · %d Hz · ≈ %.0f ms", label, rate, float64(frames+target)/float64(rate)*1000)
	return h, nil
}
