package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"sync"
	"syscall"
	"time"
	"unsafe"

	webview2 "github.com/jchv/go-webview2"
	"github.com/jchv/go-webview2/webviewloader"
	"golang.org/x/sys/windows"
	"golang.org/x/sys/windows/registry"
)

var testMode = os.Getenv("JBCP_TEST") == "1"

var (
	user32   = windows.NewLazySystemDLL("user32.dll")
	kernel32 = windows.NewLazySystemDLL("kernel32.dll")
	winmm    = windows.NewLazySystemDLL("winmm.dll")

	pMessageBox     = user32.NewProc("MessageBoxW")
	pShowWindow     = user32.NewProc("ShowWindow")
	pSetForeground  = user32.NewProc("SetForegroundWindow")
	pIsIconic       = user32.NewProc("IsIconic")
	pGetLong        = user32.NewProc("GetWindowLongW")
	pSetLong        = user32.NewProc("SetWindowLongW")
	pGetPlacement   = user32.NewProc("GetWindowPlacement")
	pSetPlacement   = user32.NewProc("SetWindowPlacement")
	pSetWindowPos   = user32.NewProc("SetWindowPos")
	pMonitorFromWin = user32.NewProc("MonitorFromWindow")
	pGetMonitorInfo = user32.NewProc("GetMonitorInfoW")
	pExecState      = kernel32.NewProc("SetThreadExecutionState")

	pInNum    = winmm.NewProc("midiInGetNumDevs")
	pInCaps   = winmm.NewProc("midiInGetDevCapsW")
	pInOpen   = winmm.NewProc("midiInOpen")
	pInStart  = winmm.NewProc("midiInStart")
	pInReset  = winmm.NewProc("midiInReset")
	pInClose  = winmm.NewProc("midiInClose")
	pOutNum   = winmm.NewProc("midiOutGetNumDevs")
	pOutCaps  = winmm.NewProc("midiOutGetDevCapsW")
	pOutOpen  = winmm.NewProc("midiOutOpen")
	pOutShort = winmm.NewProc("midiOutShortMsg")
	pOutReset = winmm.NewProc("midiOutReset")
	pOutClose = winmm.NewProc("midiOutClose")
)

func fatal(err error) {
	t, _ := windows.UTF16PtrFromString("JB ChordPilot ne peut pas démarrer.\n\n" + err.Error())
	c, _ := windows.UTF16PtrFromString(appName)
	pMessageBox.Call(0, uintptr(unsafe.Pointer(t)), uintptr(unsafe.Pointer(c)), 0x10)
	os.Exit(1)
}

func documents() string {
	if p, err := windows.KnownFolderPath(windows.FOLDERID_Documents, 0); err == nil {
		return p
	}
	h, _ := os.UserHomeDir()
	return filepath.Join(h, "Documents")
}

// reveal ouvre le dossier avec le fichier sélectionné, prêt à glisser dans WhatsApp.
func reveal(p string) {
	c := exec.Command("explorer.exe")
	c.SysProcAttr = &syscall.SysProcAttr{CmdLine: `explorer.exe /select,"` + p + `"`}
	if c.Start() == nil {
		go c.Wait()
	}
}

// ---- fenêtre

var (
	wv       webview2.WebView
	wvMu     sync.Mutex
	full     bool
	oldStyle uintptr
	oldPlace windowPlacement
)

type rect struct{ l, t, r, b int32 }
type windowPlacement struct {
	length, flags, show uint32
	min, max            [2]int32
	normal              rect
}
type monitorInfo struct {
	size          uint32
	monitor, work rect
	flags         uint32
}

func onUI(f func(hwnd uintptr)) {
	wvMu.Lock()
	w := wv
	wvMu.Unlock()
	if w != nil {
		w.Dispatch(func() { f(uintptr(w.Window())) })
	}
}

func hasWindow() bool { wvMu.Lock(); defer wvMu.Unlock(); return wv != nil }

// seulement pour l'essai automatique : fait jouer un script dans la vraie fenêtre
func evalWindow(js string) { onUI(func(uintptr) { wv.Eval(js) }) }

func focusWindow() {
	onUI(func(h uintptr) {
		if r, _, _ := pIsIconic.Call(h); r != 0 {
			pShowWindow.Call(h, 9)
		}
		pSetForeground.Call(h)
	})
}

func setFullscreen(on bool) {
	onUI(func(h uintptr) {
		if on == full {
			return
		}
		const gwlStyle = ^uintptr(15) // -16
		if on {
			oldStyle, _, _ = pGetLong.Call(h, gwlStyle)
			oldPlace.length = uint32(unsafe.Sizeof(oldPlace))
			pGetPlacement.Call(h, uintptr(unsafe.Pointer(&oldPlace)))
			m, _, _ := pMonitorFromWin.Call(h, 2)
			mi := monitorInfo{}
			mi.size = uint32(unsafe.Sizeof(mi))
			if r, _, _ := pGetMonitorInfo.Call(m, uintptr(unsafe.Pointer(&mi))); r == 0 {
				return
			}
			pSetLong.Call(h, gwlStyle, oldStyle&^0xCF0000)
			q := mi.monitor
			pSetWindowPos.Call(h, 0, uintptr(q.l), uintptr(q.t), uintptr(q.r-q.l), uintptr(q.b-q.t), 0x0220)
		} else {
			pSetLong.Call(h, gwlStyle, oldStyle)
			pSetPlacement.Call(h, uintptr(unsafe.Pointer(&oldPlace)))
			pSetWindowPos.Call(h, 0, 0, 0, 0, 0, 0x0227)
		}
		full = on
	})
}

func runWindow(url, dir string) {
	runtime.LockOSThread()
	pExecState.Call(0x80000003) // ni veille ni écran noir pendant le culte
	if v, err := webviewloader.GetInstalledVersion(); err == nil && v != "" {
		w := webview2.NewWithOptions(webview2.WebViewOptions{
			DataPath: filepath.Join(dir, "webview"), AutoFocus: true, Debug: testMode,
			WindowOptions: webview2.WindowOptions{Title: appName + " - by JB Praise", Width: 1280, Height: 800, IconId: 1, Center: true},
		})
		if w != nil {
			w.SetSize(960, 640, webview2.HintMin)
			pShowWindow.Call(uintptr(w.Window()), 3)
			w.Navigate(url)
			wvMu.Lock()
			wv = w
			wvMu.Unlock()
			w.Run()
			return
		}
	}
	// Windows sans WebView2 : même interface dans le navigateur. Le programme s'arrête quand l'onglet est fermé.
	exec.Command("rundll32", "url.dll,FileProtocolHandler", url).Start()
	idle := 0
	for idle < 15 {
		time.Sleep(2 * time.Second)
		if curApp != nil && curApp.ui.count() > 0 {
			idle = 0
		} else {
			idle++
		}
	}
}

// ---- MIDI (WinMM)

type midiCaps struct {
	mid, pid uint16
	version  uint32
	name     [32]uint16
	rest     [32]byte // support (entrée) ou technologie, voix… (sortie)
}

var (
	curApp  *app
	msgs    = make(chan uint32, 4096)
	outMu   sync.Mutex
	outName string // sortie voulue
	outH    uintptr
)

// Appelée par Windows : on ne fait que déposer la note.
var midiCB = syscall.NewCallback(func(h, msg, inst, p1, p2 uintptr) uintptr {
	if uint32(msg) == 0x3C3 && p1&0xFF < 0xF0 {
		select {
		case msgs <- uint32(p1):
		default:
		}
	}
	return 0
})

func ports(num, caps *windows.LazyProc, size uintptr) []string {
	n, _, _ := num.Call()
	out := []string{}
	for i := uintptr(0); i < n; i++ {
		var c midiCaps
		s := "MIDI"
		if r, _, _ := caps.Call(i, uintptr(unsafe.Pointer(&c)), size); r == 0 {
			s = windows.UTF16ToString(c.name[:])
		}
		out = append(out, s)
	}
	return out
}

func openOut(names []string) {
	if outH != 0 {
		pOutReset.Call(outH)
		pOutClose.Call(outH)
		outH = 0
	}
	for i, n := range names {
		if n == outName && n != "" {
			var h uintptr
			if r, _, _ := pOutOpen.Call(uintptr(unsafe.Pointer(&h)), uintptr(i), 0, 0, 0); r == 0 {
				outH = h
			}
			return
		}
	}
}

var rescan = make(chan struct{}, 1)

func setMidiOut(s string) error {
	outMu.Lock()
	outName = s
	openOut(ports(pOutNum, pOutCaps, 84))
	outMu.Unlock()
	select {
	case rescan <- struct{}{}:
	default:
	}
	return nil
}

func same(a, b []string) bool {
	if len(a) != len(b) {
		return false
	}
	for i := range a {
		if a[i] != b[i] {
			return false
		}
	}
	return true
}

func runMidi(a *app) {
	curApp = a
	go func() {
		for m := range msgs {
			outMu.Lock()
			if outH != 0 {
				pOutShort.Call(outH, uintptr(m))
			}
			outMu.Unlock()
			if s := m & 0xF0; s == 0x80 || s == 0x90 || s == 0xB0 {
				a.note(byte(m), byte(m>>8), byte(m>>16))
			}
		}
	}()
	open := map[int]uintptr{}
	var ins, outs []string
	last := midiState{}
	closeAll := func() {
		for i, h := range open {
			pInReset.Call(h)
			pInClose.Call(h)
			delete(open, i)
		}
	}
	first := true
	for {
		ni, no := ports(pInNum, pInCaps, 76), ports(pOutNum, pOutCaps, 84)
		outMu.Lock()
		thru := outName
		if !same(no, outs) {
			outs = no
			openOut(no)
		}
		okOut := outH != 0
		outMu.Unlock()
		if !same(ni, ins) {
			closeAll()
			ins = ni
		}
		st := midiState{In: []string{}, Busy: []string{}, Outs: no}
		if okOut {
			st.Out = thru
		}
		for i, n := range ins {
			if thru != "" && n == thru { // le port virtuel de renvoi ne doit jamais revenir vers nous (boucle)
				if h := open[i]; h != 0 {
					pInReset.Call(h)
					pInClose.Call(h)
					delete(open, i)
				}
				continue
			}
			if open[i] == 0 { // port libre, ou libéré depuis par un autre logiciel
				var h uintptr
				if r, _, _ := pInOpen.Call(uintptr(unsafe.Pointer(&h)), uintptr(i), midiCB, 0, 0x30000); r == 0 {
					pInStart.Call(h)
					open[i] = h
				}
			}
			if open[i] != 0 {
				st.In = append(st.In, n)
			} else {
				st.Busy = append(st.Busy, n)
			}
		}
		if first || !same(st.In, last.In) || !same(st.Busy, last.Busy) || !same(st.Outs, last.Outs) || st.Out != last.Out {
			a.setMidi(st)
			last, first = st, false
		}
		select {
		case <-rescan:
		case <-time.After(2 * time.Second):
		}
	}
}

// machineID : l'identifiant interne de Windows, le même que pour Layers Keys
func machineID() string {
	k, err := registry.OpenKey(registry.LOCAL_MACHINE, `SOFTWARE\Microsoft\Cryptography`, registry.QUERY_VALUE|registry.WOW64_64KEY)
	if err == nil {
		defer k.Close()
		if s, _, err := k.GetStringValue("MachineGuid"); err == nil && s != "" {
			return "windows|" + s
		}
	}
	return "windows-inconnu|" + os.Getenv("COMPUTERNAME")
}

func licenceDirs(dir string) []string {
	pd := os.Getenv("ProgramData")
	if pd == "" {
		pd = `C:\ProgramData`
	}
	return []string{filepath.Join(pd, "JB Praise", "ChordPilot"), dir}
}

func openLicence(dir string) *licence { return newLicence(machineID(), licenceDirs(dir)) }
