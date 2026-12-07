package main

import (
	"errors"
	"os"
	"syscall"
	"unsafe"
)

var pSHFileOp = syscall.NewLazyDLL("shell32.dll").NewProc("SHFileOperationW")

// osTrash met le fichier dans la Corbeille de Windows (récupérable tant qu'on ne la vide pas)
func osTrash(path string) error {
	u, err := syscall.UTF16FromString(path)
	if err != nil {
		return err
	}
	from := append(u, 0)                                 // liste terminée par deux zéros
	const foDelete, flags = 3, 0x4 | 0x10 | 0x40 | 0x400 // silencieux, sans question, vers la corbeille, sans fenêtre d'erreur
	var r uintptr
	if unsafe.Sizeof(uintptr(0)) == 8 {
		op := struct {
			hwnd    uintptr
			fn      uint32
			from    *uint16
			to      *uint16
			flags   uint16
			aborted int32
			maps    uintptr
			title   *uint16
		}{fn: foDelete, from: &from[0], flags: flags}
		r, _, _ = pSHFileOp.Call(uintptr(unsafe.Pointer(&op)))
	} else { // 32 bits : structure serrée sur 1 octet (30 octets)
		var b [30]byte
		*(*uint32)(unsafe.Pointer(&b[4])) = foDelete
		*(*uintptr)(unsafe.Pointer(&b[8])) = uintptr(unsafe.Pointer(&from[0]))
		*(*uint16)(unsafe.Pointer(&b[16])) = flags
		r, _, _ = pSHFileOp.Call(uintptr(unsafe.Pointer(&b[0])))
	}
	if _, err := os.Stat(path); err == nil {
		return errors.New("fichier en cours d'utilisation")
	}
	_ = r
	return nil
}
