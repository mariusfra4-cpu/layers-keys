//go:build !vst3

package main

import (
	"runtime"
	"runtime/debug"
	"syscall"
	"unsafe"
)

func init() { runtime.LockOSThread() }

func main() {
	call(pCoInitializeEx, 0, 2) // COINIT_APARTMENTTHREADED : nécessaire à la fenêtre « Ouvrir »
	call(pSetProcessDPIAw)      // dessin net quand Windows agrandit l'affichage (125 %, 150 %)
	eng := NewEngine()
	a := &winApp{eng: eng, scale: 1}
	theApp = a
	a.ui = NewUI(eng, a, configPath())
	a.ui.OnRescan = func() { a.scanMidi(true) }

	// taille de l'interface (Paramètres) : Auto = la plus grande qui tient sur l'écran ; un petit écran la réduit
	a.base = a.fitScale(24, 56)
	a.scale = a.base
	a.cw, a.ch = scaledSize(WinW, a.scale), scaledSize(WinH, a.scale)

	hinst := call(pGetModuleHandle, 0)
	class := u16("LayersKeysWindow")
	icon := call(pLoadIcon, hinst, 1)
	wc := wndClassEx{
		cursor:   call(pLoadCursor, 0, 32512),
		instance: hinst,
		class:    class,
		icon:     icon,
		iconSm:   icon,
		wndProc:  syscall.NewCallback(wndProcThunk),
	}
	wc.size = uint32(unsafe.Sizeof(wc))
	call(pRegisterClassEx, ptr(&wc))

	style := uintptr(winStyle)
	rc := rectT{0, 0, int32(a.cw), int32(a.ch)}
	call(pAdjustWindowRect, ptr(&rc), style, 0, 0)
	hwnd := call(pCreateWindowEx, 0, uintptr(unsafe.Pointer(class)), uintptr(unsafe.Pointer(u16("Layers Keys  ·  By JB Praise"))), style,
		uintptr(cwUseDefault), uintptr(cwUseDefault), uintptr(rc.right-rc.left), uintptr(rc.bottom-rc.top), 0, 0, hinst, 0)
	if hwnd == 0 {
		fatal("Impossible d'ouvrir la fenêtre.")
		return
	}
	a.hwnd = hwnd
	if !a.setupGraphics() {
		fatal("Impossible de préparer l'affichage.")
		return
	}

	asioWindow = hwnd
	asioResetHook = func() { call(pPostMessage, a.hwnd, wmApp+2, 0, 0) }
	debug.SetGCPercent(400) // moins de pauses du ramasse-miettes = moins de craquements
	a.ui.StartAudio()
	a.scanMidi(true)
	call(pSetTimer, hwnd, 1, winTickMs, 0)

	call(pShowWindow, hwnd, 5)
	call(pUpdateWindow, hwnd)

	var m msgT
	for {
		r := int32(call(pGetMessage, ptr(&m), 0, 0, 0))
		if r <= 0 {
			break
		}
		call(pTranslateMessage, ptr(&m))
		call(pDispatchMessage, ptr(&m))
	}
}
