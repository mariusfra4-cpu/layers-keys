package main

import (
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"syscall"
	"unicode/utf16"
	"unsafe"
)

var (
	user32   = syscall.NewLazyDLL("user32.dll")
	comdlg32 = syscall.NewLazyDLL("comdlg32.dll")
	ole32    = syscall.NewLazyDLL("ole32.dll")
	shell32  = syscall.NewLazyDLL("shell32.dll")
)

func hide(c *exec.Cmd) {
	const createNoWindow = 0x08000000
	c.SysProcAttr = &syscall.SysProcAttr{HideWindow: true, CreationFlags: createNoWindow}
}

func fatal(s string) {
	t, _ := syscall.UTF16PtrFromString(s)
	c, _ := syscall.UTF16PtrFromString("MOV en MP4")
	user32.NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(t)), uintptr(unsafe.Pointer(c)), 0x10)
}

type openFileName struct {
	size                      uint32
	owner, instance           uintptr
	filter, customFilter      *uint16
	maxCustom, filterIndex    uint32
	file                      *uint16
	maxFile                   uint32
	fileTitle                 *uint16
	maxFileTitle              uint32
	initialDir, title         *uint16
	flags                     uint32
	fileOffset, fileExtension uint16
	defExt                    *uint16
	custData, hook            uintptr
	templateName              *uint16
	reserved                  uintptr
	reserved2, flagsEx        uint32
}

func pickFiles() []string {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	ole32.NewProc("CoInitializeEx").Call(0, 2)
	defer ole32.NewProc("CoUninitialize").Call()

	filter := utf16.Encode([]rune("Vidéos MOV\x00*.mov;*.qt\x00Toutes les vidéos\x00*.mov;*.qt;*.mp4;*.m4v;*.avi;*.mkv;*.wmv;*.webm\x00\x00"))
	title, _ := syscall.UTF16PtrFromString("Choisir des vidéos MOV")
	buf := make([]uint16, 65535)
	owner, _, _ := user32.NewProc("GetForegroundWindow").Call()
	o := openFileName{owner: owner, filter: &filter[0], filterIndex: 1, file: &buf[0],
		maxFile: uint32(len(buf)), title: title,
		// EXPLORER | FILEMUSTEXIST | PATHMUSTEXIST | ALLOWMULTISELECT | HIDEREADONLY | NOCHANGEDIR
		flags: 0x80000 | 0x1000 | 0x800 | 0x200 | 0x4 | 0x8}
	o.size = uint32(unsafe.Sizeof(o))
	ok, _, _ := comdlg32.NewProc("GetOpenFileNameW").Call(uintptr(unsafe.Pointer(&o)))
	if ok == 0 {
		return nil
	}
	return splitPicked(buf)
}

func reveal(path string) {
	verb, _ := syscall.UTF16PtrFromString("open")
	exe, _ := syscall.UTF16PtrFromString("explorer.exe")
	args, _ := syscall.UTF16PtrFromString(`/select,"` + path + `"`)
	shell32.NewProc("ShellExecuteW").Call(0, uintptr(unsafe.Pointer(verb)), uintptr(unsafe.Pointer(exe)),
		uintptr(unsafe.Pointer(args)), 0, 1)
}

func openWindow(url string) error {
	profile := filepath.Join(os.Getenv("LOCALAPPDATA"), "MOV en MP4", "fenetre")
	for _, env := range []string{"ProgramFiles(x86)", "ProgramFiles", "LOCALAPPDATA"} {
		for _, rel := range []string{`Microsoft\Edge\Application\msedge.exe`, `Google\Chrome\Application\chrome.exe`} {
			p := filepath.Join(os.Getenv(env), rel)
			if _, err := os.Stat(p); err != nil {
				continue
			}
			if exec.Command(p, "--app="+url, "--user-data-dir="+profile, "--window-size=1100,780",
				"--no-first-run", "--no-default-browser-check").Start() == nil {
				return nil
			}
		}
	}
	verb, _ := syscall.UTF16PtrFromString("open")
	u, _ := syscall.UTF16PtrFromString(url)
	r, _, _ := shell32.NewProc("ShellExecuteW").Call(0, uintptr(unsafe.Pointer(verb)), uintptr(unsafe.Pointer(u)), 0, 0, 1)
	if r <= 32 {
		return errors.New("aucun navigateur trouvé")
	}
	return nil
}
