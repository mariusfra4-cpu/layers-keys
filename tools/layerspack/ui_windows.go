//go:build windows

package main

// Fenêtre de Layers Pack (Windows) : contrôles natifs du système (liste, boutons dessinés), rien d'externe.

import (
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"unicode/utf16"
	"unsafe"
)

var (
	user32   = syscall.NewLazyDLL("user32.dll")
	gdi32    = syscall.NewLazyDLL("gdi32.dll")
	kernel32 = syscall.NewLazyDLL("kernel32.dll")
	comctl32 = syscall.NewLazyDLL("comctl32.dll")
	comdlg32 = syscall.NewLazyDLL("comdlg32.dll")
	shell32  = syscall.NewLazyDLL("shell32.dll")
	ole32    = syscall.NewLazyDLL("ole32.dll")
	uxtheme  = syscall.NewLazyDLL("uxtheme.dll")
	winmm    = syscall.NewLazyDLL("winmm.dll")
	dwmapi   = syscall.NewLazyDLL("dwmapi.dll")

	pRegisterClassExW     = user32.NewProc("RegisterClassExW")
	pCreateWindowExW      = user32.NewProc("CreateWindowExW")
	pDefWindowProcW       = user32.NewProc("DefWindowProcW")
	pCallWindowProcW      = user32.NewProc("CallWindowProcW")
	pSetWindowLongPtrW    = user32.NewProc("SetWindowLongPtrW")
	pGetMessageW          = user32.NewProc("GetMessageW")
	pTranslateMessage     = user32.NewProc("TranslateMessage")
	pDispatchMessageW     = user32.NewProc("DispatchMessageW")
	pIsDialogMessageW     = user32.NewProc("IsDialogMessageW")
	pPostQuitMessage      = user32.NewProc("PostQuitMessage")
	pPostMessageW         = user32.NewProc("PostMessageW")
	pSendMessageW         = user32.NewProc("SendMessageW")
	pShowWindow           = user32.NewProc("ShowWindow")
	pUpdateWindow         = user32.NewProc("UpdateWindow")
	pDestroyWindow        = user32.NewProc("DestroyWindow")
	pMoveWindow           = user32.NewProc("MoveWindow")
	pGetClientRect        = user32.NewProc("GetClientRect")
	pInvalidateRect       = user32.NewProc("InvalidateRect")
	pBeginPaint           = user32.NewProc("BeginPaint")
	pEndPaint             = user32.NewProc("EndPaint")
	pFillRect             = user32.NewProc("FillRect")
	pDrawTextW            = user32.NewProc("DrawTextW")
	pLoadCursorW          = user32.NewProc("LoadCursorW")
	pSetCursor            = user32.NewProc("SetCursor")
	pLoadIconW            = user32.NewProc("LoadIconW")
	pMessageBoxW          = user32.NewProc("MessageBoxW")
	pSetFocus             = user32.NewProc("SetFocus")
	pGetKeyState          = user32.NewProc("GetKeyState")
	pEnableWindow         = user32.NewProc("EnableWindow")
	pSetWindowTextW       = user32.NewProc("SetWindowTextW")
	pGetWindowTextW       = user32.NewProc("GetWindowTextW")
	pGetWindowTextLengthW = user32.NewProc("GetWindowTextLengthW")
	pSetProcessDPIAware   = user32.NewProc("SetProcessDPIAware")
	pGetDC                = user32.NewProc("GetDC")
	pReleaseDC            = user32.NewProc("ReleaseDC")
	pGetSystemMetrics     = user32.NewProc("GetSystemMetrics")
	pGetWindowRect        = user32.NewProc("GetWindowRect")
	pSetWindowPos         = user32.NewProc("SetWindowPos")

	pCreateFontW         = gdi32.NewProc("CreateFontW")
	pSelectObject        = gdi32.NewProc("SelectObject")
	pDeleteObject        = gdi32.NewProc("DeleteObject")
	pCreateSolidBrush    = gdi32.NewProc("CreateSolidBrush")
	pCreatePen           = gdi32.NewProc("CreatePen")
	pRoundRect           = gdi32.NewProc("RoundRect")
	pSetTextColor        = gdi32.NewProc("SetTextColor")
	pSetBkMode           = gdi32.NewProc("SetBkMode")
	pSetBkColor          = gdi32.NewProc("SetBkColor")
	pGetDeviceCaps       = gdi32.NewProc("GetDeviceCaps")
	pCreateCompatibleDC  = gdi32.NewProc("CreateCompatibleDC")
	pCreateCompatibleBmp = gdi32.NewProc("CreateCompatibleBitmap")
	pBitBlt              = gdi32.NewProc("BitBlt")
	pDeleteDC            = gdi32.NewProc("DeleteDC")

	pGetModuleHandleW = kernel32.NewProc("GetModuleHandleW")

	pInitCommonControlsEx = comctl32.NewProc("InitCommonControlsEx")
	pImageListCreate      = comctl32.NewProc("ImageList_Create")

	pGetOpenFileNameW = comdlg32.NewProc("GetOpenFileNameW")
	pGetSaveFileNameW = comdlg32.NewProc("GetSaveFileNameW")

	pSHBrowseForFolderW   = shell32.NewProc("SHBrowseForFolderW")
	pSHGetPathFromIDListW = shell32.NewProc("SHGetPathFromIDListW")
	pDragAcceptFiles      = shell32.NewProc("DragAcceptFiles")
	pDragQueryFileW       = shell32.NewProc("DragQueryFileW")
	pDragFinish           = shell32.NewProc("DragFinish")
	pCoInitializeEx       = ole32.NewProc("CoInitializeEx")
	pCoTaskMemFree        = ole32.NewProc("CoTaskMemFree")
	pSetWindowTheme       = uxtheme.NewProc("SetWindowTheme")
	pPlaySoundW           = winmm.NewProc("PlaySoundW")
	pDwmSetWindowAttr     = dwmapi.NewProc("DwmSetWindowAttribute")
)

func call(p *syscall.LazyProc, a ...uintptr) uintptr {
	if p.Find() != nil {
		return 0
	}
	r, _, _ := p.Call(a...)
	return r
}

func u16(s string) *uint16 {
	p, _ := syscall.UTF16PtrFromString(strings.ReplaceAll(s, "\x00", ""))
	return p
}
func up(s string) uintptr { return uintptr(unsafe.Pointer(u16(s))) }

func send(h uintptr, msg uint32, w, l uintptr) uintptr {
	return call(pSendMessageW, h, uintptr(msg), w, l)
}

type rect struct{ L, T, R, B int32 }
type point struct{ X, Y int32 }
type msgT struct {
	hwnd    uintptr
	message uint32
	wParam  uintptr
	lParam  uintptr
	time    uint32
	pt      point
	priv    uint32
}
type wndClassEx struct {
	size       uint32
	style      uint32
	wndProc    uintptr
	clsExtra   int32
	wndExtra   int32
	instance   uintptr
	icon       uintptr
	cursor     uintptr
	background uintptr
	menuName   *uint16
	className  *uint16
	iconSm     uintptr
}
type paintStruct struct {
	hdc       uintptr
	erase     int32
	rc        rect
	restore   int32
	incUpdate int32
	reserved  [32]byte
}
type nmhdr struct {
	hwndFrom uintptr
	idFrom   uintptr
	code     int32
}
type nmItemActivate struct {
	hdr      nmhdr
	iItem    int32
	iSubItem int32
	newState uint32
	oldState uint32
	changed  uint32
	pt       point
	lParam   uintptr
	keyFlags uint32
}
type nmCustomDraw struct {
	hdr       nmhdr
	stage     uint32
	hdc       uintptr
	rc        rect
	itemSpec  uintptr
	itemState uint32
	itemParam uintptr
}
type nmLVCustomDraw struct {
	nmcd      nmCustomDraw
	clrText   uint32
	clrTextBk uint32
	subItem   int32
}
type lvItem struct {
	mask      uint32
	iItem     int32
	iSubItem  int32
	state     uint32
	stateMask uint32
	text      *uint16
	textMax   int32
	image     int32
	lParam    uintptr
	indent    int32
	groupID   int32
	cColumns  uint32
	puColumns uintptr
	piColFmt  uintptr
	iGroup    int32
}
type lvColumn struct {
	mask    uint32
	fmt     int32
	cx      int32
	text    *uint16
	textMax int32
	sub     int32
	image   int32
	order   int32
	cxMin   int32
	cxDef   int32
	cxIdeal int32
}
type drawItem struct {
	ctlType uint32
	ctlID   uint32
	itemID  uint32
	action  uint32
	state   uint32
	hwnd    uintptr
	hdc     uintptr
	rc      rect
	data    uintptr
}
type openFileName struct {
	structSize    uint32
	owner         uintptr
	instance      uintptr
	filter        *uint16
	customFilter  *uint16
	maxCustFilter uint32
	filterIndex   uint32
	file          *uint16
	maxFile       uint32
	fileTitle     *uint16
	maxFileTitle  uint32
	initialDir    *uint16
	title         *uint16
	flags         uint32
	fileOffset    uint16
	fileExt       uint16
	defExt        *uint16
	custData      uintptr
	hook          uintptr
	template      *uint16
	reserved      uintptr
	reserved2     uint32
	flagsEx       uint32
}
type browseInfo struct {
	owner       uintptr
	root        uintptr
	displayName *uint16
	title       *uint16
	flags       uint32
	callback    uintptr
	lParam      uintptr
	image       int32
}

const (
	wmDestroy        = 0x0002
	wmSize           = 0x0005
	wmSetFocus       = 0x0007
	wmKillFocus      = 0x0008
	wmPaint          = 0x000F
	wmClose          = 0x0010
	wmEraseBkgnd     = 0x0014
	wmSetFont        = 0x0030
	wmGetMinMax      = 0x0024
	wmDrawItem       = 0x002B
	wmNotify         = 0x004E
	wmKeyDown        = 0x0100
	wmChar           = 0x0102
	wmCommand        = 0x0111
	wmCtlColorEdit   = 0x0133
	wmCtlColorStatic = 0x0138
	wmGetDlgCode     = 0x0087
	wmDropFiles      = 0x0233
	wmApp            = 0x8000
	wmSetCursor      = 0x0020

	lvmSetBkColor     = 0x1001
	lvmSetImageList   = 0x1003
	lvmGetItemCount   = 0x1004
	lvmDeleteAllItems = 0x1009
	lvmGetNextItem    = 0x100C
	lvmEnsureVisible  = 0x1013
	lvmGetHeader      = 0x101F
	lvmSetColumnWidth = 0x101E
	lvmSetTextColor   = 0x1024
	lvmSetTextBkColor = 0x1026
	lvmSetItemState   = 0x102B
	lvmGetItemState   = 0x102C
	lvmSetExStyle     = 0x1036
	lvmGetSubItemRect = 0x1038
	lvmInsertItemW    = 0x104D
	lvmInsertColumnW  = 0x1061
	lvmSetItemTextW   = 0x1074
	lvmRedrawItems    = 0x1015

	nmClick        = -2
	nmDblClk       = -3
	nmCustomDrawN  = -12
	lvnItemChanged = -101
	lvnKeyDown     = -155
	lvnBeginScroll = -180
)

const (
	idOpen = 100 + iota
	idSave
	idSaveAs
	idRename
	idExtractOne
	idExtractEach
	idRemove
	idClean
	idNumber
	idCopyLib
	idCheckAll
	idPlay
)

func rgb(r, g, b uint32) uint32 { return r | g<<8 | b<<16 }

var (
	colBg     = rgb(8, 13, 23)
	colPanel  = rgb(13, 20, 36)
	colLine   = rgb(28, 39, 64)
	colText   = rgb(232, 238, 251)
	colMuted  = rgb(138, 151, 176)
	colGold   = rgb(224, 181, 74)
	colBtn    = rgb(22, 33, 58)
	colBtnOn  = rgb(34, 50, 84)
	colRedBg  = rgb(58, 24, 32)
	colRedTx  = rgb(255, 154, 166)
	colRedLn  = rgb(122, 42, 54)
	colSel    = rgb(30, 44, 74)
	colRowAlt = rgb(11, 17, 31)
)

type app struct {
	hwnd, list, edit uintptr
	inst             uintptr
	dpi              int
	fNorm, fBold     uintptr
	fBig, fSmall     uintptr
	btns             map[int]uintptr
	pack             *Pack
	busy             bool
	status           string
	editIdx          int
	editOld          uintptr
	listOld          uintptr
	editDone         bool
	result           chan func()
	wav              []byte
	boxes            [3]rect
}

var A app

func (a *app) sc(v int) int32 { return int32(v * a.dpi / 96) }

func (a *app) font(size int, weight int) uintptr {
	return call(pCreateFontW, uintptr(-a.sc(size)), 0, 0, 0, uintptr(weight), 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
}

func main() {
	runtime.LockOSThread()
	call(pSetProcessDPIAware)
	call(pCoInitializeEx, 0, 2)
	icc := [2]uint32{8, 0x1 | 0x4000} // ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES
	call(pInitCommonControlsEx, uintptr(unsafe.Pointer(&icc)))
	a := &A
	a.result = make(chan func(), 8)
	a.btns = map[int]uintptr{}
	a.inst = call(pGetModuleHandleW, 0)
	dc := call(pGetDC, 0)
	a.dpi = int(call(pGetDeviceCaps, dc, 88))
	call(pReleaseDC, 0, dc)
	if a.dpi < 96 {
		a.dpi = 96
	}
	a.fNorm = a.font(15, 600)
	a.fBold = a.font(15, 700)
	a.fBig = a.font(24, 700)
	a.fSmall = a.font(13, 500)

	cls := u16("LayersPackWin")
	wc := wndClassEx{wndProc: syscall.NewCallback(wndProc), instance: a.inst, className: cls,
		cursor: call(pLoadCursorW, 0, 32512), icon: call(pLoadIconW, a.inst, 1)}
	wc.size = uint32(unsafe.Sizeof(wc))
	wc.iconSm = wc.icon
	call(pRegisterClassExW, uintptr(unsafe.Pointer(&wc)))
	w, h := a.sc(1200), a.sc(760)
	sw, sh := int32(call(pGetSystemMetrics, 0)), int32(call(pGetSystemMetrics, 1))
	if w > sw-40 {
		w = sw - 40
	}
	if h > sh-80 {
		h = sh - 80
	}
	a.hwnd = call(pCreateWindowExW, 0x10 /* WS_EX_ACCEPTFILES */, uintptr(unsafe.Pointer(cls)), up("Layers Pack"),
		0x10CF0000|0x02000000, /* WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN */
		uintptr((sw-w)/2), uintptr((sh-h)/2), uintptr(w), uintptr(h), 0, 0, a.inst, 0)
	dark := int32(1)
	call(pDwmSetWindowAttr, a.hwnd, 20, uintptr(unsafe.Pointer(&dark)), 4) // barre de titre sombre (Windows 10/11)
	a.create()
	a.layout()
	call(pDragAcceptFiles, a.hwnd, 1)
	if len(os.Args) > 1 {
		a.openPath(os.Args[1])
	}
	var m msgT
	for call(pGetMessageW, uintptr(unsafe.Pointer(&m)), 0, 0, 0) > 0 {
		if m.message == wmKeyDown && a.accel(m.wParam, m.hwnd) {
			continue
		}
		call(pTranslateMessage, uintptr(unsafe.Pointer(&m)))
		call(pDispatchMessageW, uintptr(unsafe.Pointer(&m)))
	}
}

func ctrlDown() bool { return int16(call(pGetKeyState, 0x11)) < 0 }

// raccourcis clavier (sauf pendant un renommage)
func (a *app) accel(vk uintptr, target uintptr) bool {
	if a.edit != 0 && target == a.edit {
		return false
	}
	if ctrlDown() {
		switch vk {
		case 'O':
			a.command(idOpen)
			return true
		case 'S':
			a.command(idSave)
			return true
		case 'A':
			a.command(idCheckAll)
			return true
		}
	}
	if target == a.list {
		switch vk {
		case 0x2E: // Suppr
			a.command(idRemove)
			return true
		case 0x71: // F2
			a.command(idRename)
			return true
		case 0x0D: // Entrée : écouter
			a.command(idPlay)
			return true
		}
	}
	return false
}

func (a *app) button(id int, text string) {
	h := call(pCreateWindowExW, 0, up("BUTTON"), up(text), 0x5000000B /* WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW */, 0, 0, 10, 10, a.hwnd, uintptr(id), a.inst, 0)
	send(h, wmSetFont, a.fNorm, 0)
	a.btns[id] = h
}

func (a *app) create() {
	a.button(idOpen, "Ouvrir un pack")
	a.button(idSave, "Enregistrer")
	a.button(idSaveAs, "Enregistrer sous…")
	a.button(idRename, "Renommer")
	a.button(idExtractOne, "Extraire en un seul SF2")
	a.button(idExtractEach, "Extraire chaque son en SF2 séparé")
	a.button(idRemove, "Retirer du pack")
	a.button(idCheckAll, "Tout cocher / décocher")
	a.button(idClean, "Nettoyer les noms (GFX, by…)")
	a.button(idNumber, "Numéroter : « Worship 01, 02… »")
	a.button(idCopyLib, "Copier dans « Layers Keys Sounds »")

	a.list = call(pCreateWindowExW, 0, up("SysListView32"), 0,
		0x50010009, /* WS_CHILD|WS_VISIBLE|WS_TABSTOP|LVS_REPORT|LVS_SHOWSELALWAYS */
		0, 0, 10, 10, a.hwnd, 50, a.inst, 0)
	send(a.list, lvmSetExStyle, 0, 0x4|0x20|0x10000) // cases à cocher, ligne entière, double tampon
	call(pSetWindowTheme, a.list, up("DarkMode_Explorer"), 0)
	if hd := send(a.list, lvmGetHeader, 0, 0); hd != 0 {
		call(pSetWindowTheme, hd, up("DarkMode_ItemsView"), 0)
		send(hd, wmSetFont, a.fSmall, 0)
	}
	send(a.list, wmSetFont, a.fNorm, 0)
	a.listOld = call(pSetWindowLongPtrW, a.list, ^uintptr(3), listProcCB) // couleur du texte de l'en-tête
	send(a.list, lvmSetBkColor, 0, uintptr(colPanel))
	send(a.list, lvmSetTextBkColor, 0, uintptr(colPanel))
	send(a.list, lvmSetTextColor, 0, uintptr(colText))
	il := call(pImageListCreate, 1, uintptr(a.sc(32)), 0x20, 1, 0) // hauteur des lignes
	send(a.list, lvmSetImageList, 1, il)
	cols := []struct {
		t     string
		w     int
		right bool
	}{{"N°", 74, false}, {"NOM DU SON  (double-clic = renommer)", 360, false}, {"BANQUE", 90, false}, {"TAILLE", 90, true}, {"ÉCOUTER", 84, false}}
	for i, c := range cols {
		col := lvColumn{mask: 0x1 | 0x2 | 0x4, cx: a.sc(c.w), text: u16(c.t)}
		if c.right {
			col.fmt = 1
		}
		send(a.list, lvmInsertColumnW, uintptr(i), uintptr(unsafe.Pointer(&col)))
	}
}

func (a *app) clientSize() (int32, int32) {
	var r rect
	call(pGetClientRect, a.hwnd, uintptr(unsafe.Pointer(&r)))
	return r.R, r.B
}

func move(h uintptr, x, y, w, ht int32) {
	call(pMoveWindow, h, uintptr(x), uintptr(y), uintptr(w), uintptr(ht), 1)
}

func (a *app) layout() {
	W, H := a.clientSize()
	s := a.sc
	top := s(64)
	x := s(250)
	bh := s(36)
	by := (top - bh) / 2
	move(a.btns[idOpen], x, by, s(170), bh)
	move(a.btns[idSave], x+s(180), by, s(150), bh)
	move(a.btns[idSaveAs], x+s(340), by, s(160), bh)
	side := s(310)
	lx, ly := s(20), top+s(16)
	lw, lh := W-side-s(20)-s(16)-lx, H-ly-s(46)
	move(a.list, lx, ly, lw, lh)
	// largeur de la colonne des noms : ce qui reste
	nameW := lw - s(74+90+90+84) - s(24)
	if nameW < s(160) {
		nameW = s(160)
	}
	send(a.list, lvmSetColumnWidth, 1, uintptr(nameW))
	sx := W - side - s(20)
	y := ly
	box := func(i int, ids []int, gap int32) {
		h0 := s(40) + int32(len(ids))*(bh+s(8)) + s(6)
		a.boxes[i] = rect{sx, y, sx + side, y + h0}
		yy := y + s(36)
		for _, id := range ids {
			move(a.btns[id], sx+s(14), yy, side-s(28), bh)
			yy += bh + s(8)
		}
		y += h0 + gap
	}
	box(0, []int{idRename, idExtractOne, idExtractEach, idRemove, idCheckAll}, s(12))
	box(1, []int{idClean, idNumber}, s(12))
	box(2, []int{idCopyLib}, 0)
	call(pInvalidateRect, a.hwnd, 0, 0)
}

func (a *app) text(dc uintptr, s string, r rect, font uintptr, col uint32, flags uintptr) {
	call(pSelectObject, dc, font)
	call(pSetTextColor, dc, uintptr(col))
	call(pSetBkMode, dc, 1)
	t := utf16.Encode([]rune(s))
	if len(t) == 0 {
		return
	}
	call(pDrawTextW, dc, uintptr(unsafe.Pointer(&t[0])), uintptr(len(t)), uintptr(unsafe.Pointer(&r)), flags|0x20|0x4|0x8000 /* SINGLELINE|VCENTER|END_ELLIPSIS */)
}

func fill(dc uintptr, r rect, col uint32) {
	b := call(pCreateSolidBrush, uintptr(col))
	call(pFillRect, dc, uintptr(unsafe.Pointer(&r)), b)
	call(pDeleteObject, b)
}

func roundBox(dc uintptr, r rect, rad int32, bg, line uint32) {
	b := call(pCreateSolidBrush, uintptr(bg))
	p := call(pCreatePen, 0, 1, uintptr(line))
	ob, op := call(pSelectObject, dc, b), call(pSelectObject, dc, p)
	call(pRoundRect, dc, uintptr(r.L), uintptr(r.T), uintptr(r.R), uintptr(r.B), uintptr(rad), uintptr(rad))
	call(pSelectObject, dc, ob)
	call(pSelectObject, dc, op)
	call(pDeleteObject, b)
	call(pDeleteObject, p)
}

func (a *app) checked() []*Preset {
	if a.pack == nil {
		return nil
	}
	n := int(send(a.list, lvmGetItemCount, 0, 0))
	var out, sel []*Preset
	for i := 0; i < n && i < len(a.pack.Presets); i++ {
		st := send(a.list, lvmGetItemState, uintptr(i), 0xF002)
		if st&0xF000 == 0x2000 {
			out = append(out, a.pack.Presets[i])
		}
		if st&2 != 0 {
			sel = append(sel, a.pack.Presets[i])
		}
	}
	if len(out) == 0 { // rien de coché : les lignes surlignées
		return sel
	}
	return out
}

func (a *app) paint() {
	var ps paintStruct
	hdc := call(pBeginPaint, a.hwnd, uintptr(unsafe.Pointer(&ps)))
	W, H := a.clientSize()
	dc := call(pCreateCompatibleDC, hdc)
	bmp := call(pCreateCompatibleBmp, hdc, uintptr(W), uintptr(H))
	ob := call(pSelectObject, dc, bmp)
	s := a.sc
	fill(dc, rect{0, 0, W, H}, colBg)
	top := s(64)
	fill(dc, rect{0, top - 1, W, top}, colLine)
	a.text(dc, "Layers Pack", rect{s(20), s(8), s(240), s(38)}, a.fBig, colGold, 0)
	a.text(dc, "éditeur de packs SF2 · by JB Praise", rect{s(20), s(36), s(240), s(56)}, a.fSmall, colMuted, 0)
	if a.pack != nil {
		name := filepath.Base(a.pack.Path)
		var tot int64
		seen := map[int]bool{}
		for sid := range a.pack.samplesOf(a.pack.Presets) {
			if !seen[sid] {
				seen[sid] = true
				tot += a.pack.sampleBytes(sid)
			}
		}
		info := fmt.Sprintf("%d sons · %s · %d sélectionnés", len(a.pack.Presets), HumanSize(tot), len(a.checked()))
		col := colMuted
		if a.pack.Dirty {
			info = "non enregistré · " + info
			col = colGold
		}
		a.text(dc, name, rect{s(770), s(10), W - s(20), s(36)}, a.fBold, colText, 2)
		a.text(dc, info, rect{s(770), s(34), W - s(20), s(56)}, a.fSmall, col, 2)
	} else {
		a.text(dc, "Aucun pack ouvert : clique « Ouvrir un pack » ou glisse un SF2 / SF3 ici", rect{s(770), s(10), W - s(20), s(56)}, a.fSmall, colMuted, 2)
	}
	titles := []string{"SÉLECTION", "NOMS", "BIBLIOTHÈQUE"}
	for i, r := range a.boxes {
		roundBox(dc, r, s(14), colPanel, colLine)
		t := titles[i]
		if i == 0 {
			t = fmt.Sprintf("SÉLECTION (%d)", len(a.checked()))
		}
		a.text(dc, t, rect{r.L + s(14), r.T + s(8), r.R - s(14), r.T + s(32)}, a.fSmall, colGold, 0)
	}
	foot := a.status
	if foot == "" {
		foot = "Double-clic sur un nom = renommer  ·  clic sur ▶ = écouter  ·  Suppr = retirer  ·  le pack n'est modifié qu'à « Enregistrer » (l'original est gardé à côté)"
	}
	fill(dc, rect{0, H - s(34), W, H - s(33)}, colLine)
	col := colMuted
	if a.status != "" {
		col = colGold
	}
	a.text(dc, foot, rect{s(20), H - s(33), W - s(20), H}, a.fSmall, col, 0)
	call(pBitBlt, hdc, 0, 0, uintptr(W), uintptr(H), dc, 0, 0, 0x00CC0020)
	call(pSelectObject, dc, ob)
	call(pDeleteObject, bmp)
	call(pDeleteDC, dc)
	call(pEndPaint, a.hwnd, uintptr(unsafe.Pointer(&ps)))
}

func (a *app) drawButton(d *drawItem) {
	id := int(d.ctlID)
	bg, line, tx := colBtn, rgb(38, 54, 79), colText
	parent := colPanel
	if id == idOpen || id == idSave || id == idSaveAs {
		parent = colBg
	}
	switch id {
	case idOpen:
		bg, line, tx = colGold, colGold, rgb(10, 16, 27)
	case idRemove:
		bg, line, tx = colRedBg, colRedLn, colRedTx
	case idSave:
		if a.pack != nil && a.pack.Dirty {
			line, tx = colGold, colGold
		}
	}
	if d.state&1 != 0 { // enfoncé
		if id == idOpen {
			bg = rgb(190, 150, 55)
		} else {
			bg = colBtnOn
		}
	}
	if d.state&4 != 0 || (a.pack == nil && id != idOpen) || a.busy { // inactif
		tx = colMuted
		if id == idOpen {
			tx = rgb(10, 16, 27)
		}
	}
	fill(d.hdc, d.rc, parent)
	roundBox(d.hdc, d.rc, a.sc(10), bg, line)
	n := call(pGetWindowTextLengthW, d.hwnd)
	buf := make([]uint16, n+1)
	call(pGetWindowTextW, d.hwnd, uintptr(unsafe.Pointer(&buf[0])), n+1)
	r := d.rc
	flags := uintptr(1) // centré
	if parent == colPanel {
		r.L += a.sc(14)
		flags = 0
	}
	a.text(d.hdc, syscall.UTF16ToString(buf), r, a.fNorm, tx, flags)
}

func (a *app) setStatus(s string) {
	a.status = s
	call(pInvalidateRect, a.hwnd, 0, 0)
}

func (a *app) refreshTop() { call(pInvalidateRect, a.hwnd, 0, 0) }

// fill la liste à partir du pack
func (a *app) fillList() {
	a.endEdit(false)
	send(a.list, lvmDeleteAllItems, 0, 0)
	if a.pack == nil {
		return
	}
	for i, p := range a.pack.Presets {
		it := lvItem{mask: 0x1, iItem: int32(i), text: u16(fmt.Sprintf("%03d", p.Orig))}
		send(a.list, lvmInsertItemW, 0, uintptr(unsafe.Pointer(&it)))
		a.setRow(i)
	}
	a.refreshTop()
}

func (a *app) setSub(i, sub int, s string) {
	it := lvItem{iSubItem: int32(sub), text: u16(s)}
	send(a.list, lvmSetItemTextW, uintptr(i), uintptr(unsafe.Pointer(&it)))
}

func (a *app) setRow(i int) {
	p := a.pack.Presets[i]
	name := p.Name()
	if name == "" {
		name = "(sans nom)"
	}
	a.setSub(i, 1, name)
	a.setSub(i, 2, fmt.Sprintf("%d : %d", p.Bank(), p.Prog()))
	a.setSub(i, 3, HumanSize(p.Size))
	a.setSub(i, 4, "▶")
}

func (a *app) msg(text string, flags uintptr) int {
	return int(call(pMessageBoxW, a.hwnd, up(text), up("Layers Pack"), flags))
}

func (a *app) errBox(err error) {
	s := err.Error()
	low := strings.ToLower(s)
	if strings.Contains(low, "being used") || strings.Contains(low, "utilisé par un autre") || strings.Contains(low, "access is denied") || strings.Contains(low, "accès refusé") {
		s += "\n\nLe pack est peut-être ouvert dans un autre logiciel (Layers Keys…). Ferme-le puis réessaie."
	}
	a.msg("Problème : "+s, 0x30)
}

// work lance une tâche longue à part : la fenêtre reste vivante, les boutons attendent.
func (a *app) work(label string, job func() error, done func(error)) {
	if a.busy {
		return
	}
	a.busy = true
	a.setStatus(label)
	for _, b := range a.btns {
		call(pInvalidateRect, b, 0, 0)
	}
	go func() {
		err := job()
		a.result <- func() {
			a.busy = false
			a.setStatus("")
			for _, b := range a.btns {
				call(pInvalidateRect, b, 0, 0)
			}
			done(err)
		}
		call(pPostMessageW, a.hwnd, wmApp+1, 0, 0)
	}()
}

// confirmDirty : propose d'enregistrer avant de changer de pack, puis continue avec next.
func (a *app) confirmDirty(next func()) {
	if a.pack == nil || !a.pack.Dirty {
		next()
		return
	}
	switch a.msg("Enregistrer les changements de « "+filepath.Base(a.pack.Path)+" » ?", 0x3|0x20) {
	case 6: // oui
		a.save(next)
	case 7: // non
		next()
	}
}

func (a *app) openPath(path string) {
	p, err := Open(path)
	if err != nil {
		a.errBox(fmt.Errorf("%s : %v", filepath.Base(path), err))
		return
	}
	if a.pack != nil {
		a.pack.Close()
	}
	a.pack = p
	a.fillList()
	call(pSetWindowTextW, a.hwnd, up("Layers Pack — "+filepath.Base(path)))
}

func (a *app) fileDialog(save bool, title, initial, ext string) (string, bool) {
	file := make([]uint16, 32768)
	copy(file, utf16.Encode([]rune(initial)))
	filter := utf16.Encode([]rune("SoundFont (SF2, SF3)\x00*.sf2;*.sf3\x00Tous les fichiers\x00*.*\x00\x00"))
	ofn := openFileName{owner: a.hwnd, filter: &filter[0], filterIndex: 1, file: &file[0], maxFile: uint32(len(file)), title: u16(title)}
	ofn.structSize = uint32(unsafe.Sizeof(ofn))
	ofn.flags = 0x8 | 0x800 | 0x80000
	proc := pGetOpenFileNameW
	if save {
		ofn.flags |= 0x2
		ofn.defExt = u16(strings.TrimPrefix(ext, "."))
		proc = pGetSaveFileNameW
	} else {
		ofn.flags |= 0x1000
	}
	r := call(proc, uintptr(unsafe.Pointer(&ofn)))
	runtime.KeepAlive(filter)
	runtime.KeepAlive(file)
	if r == 0 {
		return "", false
	}
	return syscall.UTF16ToString(file), true
}

func (a *app) folderDialog(title string) (string, bool) {
	name := make([]uint16, 260)
	path := make([]uint16, 1024)
	bi := browseInfo{owner: a.hwnd, displayName: &name[0], title: u16(title), flags: 0x1 | 0x40}
	pidl := call(pSHBrowseForFolderW, uintptr(unsafe.Pointer(&bi)))
	runtime.KeepAlive(name)
	if pidl == 0 {
		return "", false
	}
	ok := call(pSHGetPathFromIDListW, pidl, uintptr(unsafe.Pointer(&path[0])))
	call(pCoTaskMemFree, pidl)
	p := syscall.UTF16ToString(path)
	return p, ok != 0 && p != ""
}

func showInExplorer(path string) {
	if st, err := os.Stat(path); err == nil && st.IsDir() {
		exec.Command("explorer.exe", path).Start()
		return
	}
	exec.Command("explorer.exe", "/select,", path).Start()
}

func (a *app) save(after func()) {
	p := a.pack
	if len(p.Presets) == 0 {
		a.msg("Le pack ne contient plus aucun son : rien à enregistrer.\nUtilise « Ouvrir un pack » pour en recharger un.", 0x30)
		return
	}
	a.work("Enregistrement… (l'original est gardé : « "+filepath.Base(BackupPath(p.Path))+" »)", func() error {
		return p.Write(p.Path, p.Presets)
	}, func(err error) {
		if err != nil {
			a.errBox(err)
			if p.f == nil { // le pack n'a pas pu être rouvert
				a.pack = nil
			}
		} else {
			a.setStatus("Enregistré  — l'original est gardé à côté : « " + filepath.Base(BackupPath(p.Path)) + " »")
		}
		a.fillList()
		if err == nil {
			after()
		}
	})
}

func (a *app) command(id int) {
	if a.busy {
		return
	}
	a.endEdit(true)
	if id != idOpen && a.pack == nil {
		if id == idSave || id == idSaveAs {
			return
		}
		a.msg("Ouvre d'abord un pack (bouton « Ouvrir un pack »).", 0x40)
		return
	}
	a.status = ""
	switch id {
	case idOpen:
		a.confirmDirty(func() {
			if path, ok := a.fileDialog(false, "Ouvrir un pack SF2 / SF3", "", ""); ok {
				a.openPath(path)
			}
		})
	case idSave:
		a.save(func() {})
	case idSaveAs:
		p := a.pack
		base := strings.TrimSuffix(filepath.Base(p.Path), filepath.Ext(p.Path)) + " (modifié)"
		dst, ok := a.fileDialog(true, "Enregistrer le pack sous…", base+p.Ext(), p.Ext())
		if !ok {
			return
		}
		a.work("Enregistrement…", func() error { return p.Write(dst, p.Presets) }, func(err error) {
			if err != nil {
				a.errBox(err)
				return
			}
			a.openPath(dst)
			a.setStatus("Enregistré  " + dst)
		})
	case idRename:
		sel := a.checked()
		switch {
		case len(sel) == 0:
			a.msg("Clique sur un son (ou coche-les) puis « Renommer ».\nAstuce : double-clic sur un nom pour le changer directement.", 0x40)
		case len(sel) == 1:
			a.beginEdit(a.indexOf(sel[0]))
		default:
			a.numberDialog(sel, fmt.Sprintf("Nouveau nom pour les %d sons (ils seront numérotés 01, 02…) :", len(sel)))
		}
	case idNumber:
		sel := a.checked()
		if len(sel) == 0 {
			sel = a.pack.Presets
		}
		a.numberDialog(sel, fmt.Sprintf("Nom de base pour les %d sons (numérotés 01, 02…) :", len(sel)))
	case idClean:
		sel := a.checked()
		if len(sel) == 0 {
			sel = a.pack.Presets
		}
		n := 0
		for _, p := range sel {
			if c := CleanName(p.Name()); c != p.Name() {
				p.SetName(c)
				n++
			}
		}
		if n > 0 {
			a.pack.Dirty = true
		}
		a.updateRows()
		a.setStatus(fmt.Sprintf("%d nom(s) nettoyé(s). Clique « Enregistrer » pour les écrire dans le pack.", n))
	case idRemove:
		sel := a.checked()
		if len(sel) == 0 {
			a.msg("Coche les sons à retirer du pack.", 0x40)
			return
		}
		if len(sel) == len(a.pack.Presets) {
			a.msg("Impossible de retirer tous les sons : un pack doit garder au moins un son.", 0x30)
			return
		}
		if a.msg(fmt.Sprintf("Retirer %d son(s) du pack ?\n\nLe fichier n'est modifié qu'à « Enregistrer » (l'original est gardé à côté).", len(sel)), 0x4|0x30) != 6 {
			return
		}
		m := map[*Preset]bool{}
		for _, p := range sel {
			m[p] = true
		}
		a.pack.Remove(m)
		a.fillList()
		a.setStatus(fmt.Sprintf("%d son(s) retiré(s). Clique « Enregistrer » pour alléger le fichier.", len(sel)))
	case idExtractOne:
		sel := a.checked()
		if len(sel) == 0 {
			a.msg("Coche les sons à extraire.", 0x40)
			return
		}
		p := a.pack
		base := strings.TrimSuffix(filepath.Base(p.Path), filepath.Ext(p.Path)) + " - extrait"
		if len(sel) == 1 {
			base = SafeFileName(sel[0].Name())
		}
		dst, ok := a.fileDialog(true, "Extraire dans un nouveau SF2", base+p.Ext(), p.Ext())
		if !ok {
			return
		}
		if sameFile(dst, p.Path) {
			a.msg("Choisis un autre nom que le pack ouvert.", 0x30)
			return
		}
		a.work(fmt.Sprintf("Extraction de %d son(s)…", len(sel)), func() error { return p.Write(dst, sel) }, func(err error) {
			if err != nil {
				a.errBox(err)
				return
			}
			a.setStatus(fmt.Sprintf("%d son(s) extrait(s)  %s", len(sel), dst))
			showInExplorer(dst)
		})
	case idExtractEach:
		sel := a.checked()
		if len(sel) == 0 {
			a.msg("Coche les sons à extraire.", 0x40)
			return
		}
		dir, ok := a.folderDialog(fmt.Sprintf("Dossier où mettre les %d SF2 (un fichier par son)", len(sel)))
		if !ok {
			return
		}
		p := a.pack
		var n int
		a.work(fmt.Sprintf("Extraction de %d son(s)…", len(sel)), func() (err error) {
			n, err = p.ExtractEach(dir, sel)
			return
		}, func(err error) {
			if err != nil {
				a.errBox(err)
			}
			a.setStatus(fmt.Sprintf("%d fichier(s) créé(s)  %s", n, dir))
			if n > 0 {
				showInExplorer(dir)
			}
		})
	case idCopyLib:
		sel := a.checked()
		if len(sel) == 0 {
			a.msg("Coche les sons à copier dans ta bibliothèque.", 0x40)
			return
		}
		lib := a.libraryDir()
		if lib == "" {
			return
		}
		p := a.pack
		dir := filepath.Join(lib, SafeFileName(strings.TrimSuffix(filepath.Base(p.Path), filepath.Ext(p.Path))))
		var n int
		a.work(fmt.Sprintf("Copie de %d son(s) dans la bibliothèque…", len(sel)), func() (err error) {
			n, err = p.ExtractEach(dir, sel)
			return
		}, func(err error) {
			if err != nil {
				a.errBox(err)
			}
			if n > 0 {
				a.msg(fmt.Sprintf("%d son(s) copié(s) dans :\n%s\n\nDans Layers Keys : « Analyser à nouveau le dossier de sons » pour les voir.", n, dir), 0x40)
			}
		})
	case idCheckAll:
		n := int(send(a.list, lvmGetItemCount, 0, 0))
		all := len(a.checked()) < n || n == 0
		for i := 0; i < n; i++ {
			st := uint32(0x1000)
			if all {
				st = 0x2000
			}
			it := lvItem{state: st, stateMask: 0xF000}
			send(a.list, lvmSetItemState, uintptr(i), uintptr(unsafe.Pointer(&it)))
		}
		a.refreshTop()
	case idPlay:
		i := int(send(a.list, lvmGetNextItem, ^uintptr(0), 0x1)) // ligne active
		if i >= 0 && i < len(a.pack.Presets) {
			a.play(i)
		}
	}
	for _, b := range a.btns {
		call(pInvalidateRect, b, 0, 0)
	}
}

func (a *app) indexOf(p *Preset) int {
	for i, x := range a.pack.Presets {
		if x == p {
			return i
		}
	}
	return -1
}

func (a *app) updateRows() {
	for i := range a.pack.Presets {
		a.setRow(i)
	}
	a.refreshTop()
}

func (a *app) play(i int) {
	p, pr := a.pack, a.pack.Presets[i]
	call(pPlaySoundW, 0, 0, 0)
	var wav []byte
	a.work("Écoute : "+pr.Name()+"…", func() (err error) {
		wav, err = p.Preview(pr)
		return
	}, func(err error) {
		if err != nil {
			a.setStatus("« " + pr.Name() + " » : " + err.Error())
			return
		}
		a.wav = wav // gardé en mémoire tant que le son joue
		call(pPlaySoundW, uintptr(unsafe.Pointer(&a.wav[0])), 0, 0x4|0x1|0x2)
		a.setStatus("▶ " + pr.Name())
	})
}

// en-tête de la liste : texte clair sur fond sombre
var listProcCB = syscall.NewCallback(listProc)

func listProc(h uintptr, m uint32, w, l uintptr) uintptr {
	a := &A
	if m == wmNotify {
		hd := (*nmhdr)(unsafe.Pointer(l))
		if hd.code == nmCustomDrawN && hd.hwndFrom == send(h, lvmGetHeader, 0, 0) {
			cd := (*nmCustomDraw)(unsafe.Pointer(l))
			switch cd.stage {
			case 1:
				return 0x20 // NOTIFYITEMDRAW
			case 0x10001:
				call(pSetTextColor, cd.hdc, uintptr(colMuted))
				return 0
			}
		}
	}
	return call(pCallWindowProcW, a.listOld, h, uintptr(m), w, l)
}

// ---- renommage dans la liste ----

var editProcCB = syscall.NewCallback(editProc)

func (a *app) beginEdit(i int) {
	if i < 0 || i >= len(a.pack.Presets) || a.busy {
		return
	}
	a.endEdit(true)
	send(a.list, lvmEnsureVisible, uintptr(i), 0)
	r := rect{T: 1, L: 0x0} // T = numéro de colonne, L = LVIR_BOUNDS
	send(a.list, lvmGetSubItemRect, uintptr(i), uintptr(unsafe.Pointer(&r)))
	a.editIdx = i
	a.editDone = false
	a.edit = call(pCreateWindowExW, 0, up("EDIT"), up(a.pack.Presets[i].Name()),
		0x50800080, /* WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL */
		uintptr(r.L+2), uintptr(r.T+2), uintptr(r.R-r.L-4), uintptr(r.B-r.T-4), a.list, 0, a.inst, 0)
	send(a.edit, wmSetFont, a.fNorm, 0)
	send(a.edit, 0x00C5, 20, 0)          // EM_LIMITTEXT
	send(a.edit, 0x00B1, 0, ^uintptr(0)) // tout sélectionner
	a.editOld = call(pSetWindowLongPtrW, a.edit, ^uintptr(3) /* GWLP_WNDPROC = -4 */, editProcCB)
	call(pSetFocus, a.edit)
}

func (a *app) endEdit(commit bool) {
	if a.edit == 0 || a.editDone {
		return
	}
	a.editDone = true
	if commit && a.pack != nil && a.editIdx < len(a.pack.Presets) {
		n := call(pGetWindowTextLengthW, a.edit)
		buf := make([]uint16, n+1)
		call(pGetWindowTextW, a.edit, uintptr(unsafe.Pointer(&buf[0])), n+1)
		name := strings.TrimSpace(syscall.UTF16ToString(buf))
		p := a.pack.Presets[a.editIdx]
		if name != "" && name != p.Name() {
			p.SetName(name)
			a.pack.Dirty = true
			a.setRow(a.editIdx)
			a.setStatus("Renommé : « " + p.Name() + " ». Clique « Enregistrer » pour l'écrire dans le pack.")
		}
	}
	e := a.edit
	a.edit = 0
	call(pDestroyWindow, e)
	call(pSetFocus, a.list)
	call(pInvalidateRect, a.btns[idSave], 0, 0)
}

func editProc(h uintptr, m uint32, w, l uintptr) uintptr {
	a := &A
	old := a.editOld
	switch m {
	case wmGetDlgCode:
		return 0x4 | 0x80 // toutes les touches
	case wmKeyDown:
		if w == 0x0D {
			call(pPostMessageW, a.hwnd, wmApp+2, 1, 0)
			return 0
		}
		if w == 0x1B {
			call(pPostMessageW, a.hwnd, wmApp+2, 0, 0)
			return 0
		}
	case wmChar:
		if w == 0x0D || w == 0x1B {
			return 0
		}
	case wmKillFocus:
		call(pPostMessageW, a.hwnd, wmApp+2, 1, 0)
	}
	return call(pCallWindowProcW, old, h, uintptr(m), w, l)
}

// ---- petite fenêtre « nom de base » pour numéroter ----

var askState struct {
	hwnd, edit uintptr
	ok, done   bool
	text       string
}

var askProcCB = syscall.NewCallback(askProc)

func askProc(h uintptr, m uint32, w, l uintptr) uintptr {
	switch m {
	case wmCommand:
		id := w & 0xFFFF
		if id == 1 || id == 2 { // OK / Annuler
			if id == 1 {
				n := call(pGetWindowTextLengthW, askState.edit)
				buf := make([]uint16, n+1)
				call(pGetWindowTextW, askState.edit, uintptr(unsafe.Pointer(&buf[0])), n+1)
				askState.text = syscall.UTF16ToString(buf)
				askState.ok = true
			}
			askState.done = true
			return 0
		}
	case wmClose:
		askState.done = true
		return 0
	case wmCtlColorStatic, wmCtlColorEdit:
		call(pSetTextColor, w, uintptr(colText))
		col := colPanel
		if m == wmCtlColorEdit {
			col = colBg
		}
		call(pSetBkColor, w, uintptr(col))
		return brush(col)
	case wmEraseBkgnd:
		var r rect
		call(pGetClientRect, h, uintptr(unsafe.Pointer(&r)))
		fill(w, r, colPanel)
		return 1
	}
	return call(pDefWindowProcW, h, uintptr(m), w, l)
}

var brushes = map[uint32]uintptr{}

func brush(c uint32) uintptr {
	if b, ok := brushes[c]; ok {
		return b
	}
	b := call(pCreateSolidBrush, uintptr(c))
	brushes[c] = b
	return b
}

var askClass bool

func (a *app) ask(label, initial string) (string, bool) {
	if !askClass {
		wc := wndClassEx{wndProc: askProcCB, instance: a.inst, className: u16("LayersPackAsk"), cursor: call(pLoadCursorW, 0, 32512)}
		wc.size = uint32(unsafe.Sizeof(wc))
		call(pRegisterClassExW, uintptr(unsafe.Pointer(&wc)))
		askClass = true
	}
	s := a.sc
	var wr rect
	call(pGetWindowRect, a.hwnd, uintptr(unsafe.Pointer(&wr)))
	w, h := s(520), s(200)
	x, y := wr.L+(wr.R-wr.L-w)/2, wr.T+(wr.B-wr.T-h)/2
	askState.ok, askState.done, askState.text = false, false, ""
	dlg := call(pCreateWindowExW, 0x1 /* WS_EX_DLGMODALFRAME */, up("LayersPackAsk"), up("Layers Pack"),
		0x90C80000 /* WS_POPUP|WS_VISIBLE|WS_CAPTION|WS_SYSMENU */, uintptr(x), uintptr(y), uintptr(w), uintptr(h), a.hwnd, 0, a.inst, 0)
	askState.hwnd = dlg
	dark := int32(1)
	call(pDwmSetWindowAttr, dlg, 20, uintptr(unsafe.Pointer(&dark)), 4)
	lb := call(pCreateWindowExW, 0, up("STATIC"), up(label), 0x50000000, uintptr(s(20)), uintptr(s(16)), uintptr(w-s(40)), uintptr(s(40)), dlg, 0, a.inst, 0)
	send(lb, wmSetFont, a.fSmall, 0)
	askState.edit = call(pCreateWindowExW, 0x200, up("EDIT"), up(initial), 0x50810080 /* WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL */, uintptr(s(20)), uintptr(s(58)), uintptr(w-s(48)), uintptr(s(32)), dlg, 10, a.inst, 0)
	send(askState.edit, wmSetFont, a.fNorm, 0)
	send(askState.edit, 0x00C5, 16, 0)
	send(askState.edit, 0x00B1, 0, ^uintptr(0))
	ok := call(pCreateWindowExW, 0, up("BUTTON"), up("OK"), 0x50010001 /* BS_DEFPUSHBUTTON|WS_TABSTOP */, uintptr(w-s(250)), uintptr(h-s(90)), uintptr(s(110)), uintptr(s(34)), dlg, 1, a.inst, 0)
	cancel := call(pCreateWindowExW, 0, up("BUTTON"), up("Annuler"), 0x50010000, uintptr(w-s(130)), uintptr(h-s(90)), uintptr(s(110)), uintptr(s(34)), dlg, 2, a.inst, 0)
	send(ok, wmSetFont, a.fNorm, 0)
	send(cancel, wmSetFont, a.fNorm, 0)
	call(pEnableWindow, a.hwnd, 0)
	call(pSetFocus, askState.edit)
	var m msgT
	for !askState.done && call(pGetMessageW, uintptr(unsafe.Pointer(&m)), 0, 0, 0) > 0 {
		if call(pIsDialogMessageW, dlg, uintptr(unsafe.Pointer(&m))) != 0 {
			continue
		}
		call(pTranslateMessage, uintptr(unsafe.Pointer(&m)))
		call(pDispatchMessageW, uintptr(unsafe.Pointer(&m)))
	}
	call(pEnableWindow, a.hwnd, 1)
	call(pDestroyWindow, dlg)
	call(pSetFocus, a.list)
	return strings.TrimSpace(askState.text), askState.ok && strings.TrimSpace(askState.text) != ""
}

func (a *app) numberDialog(sel []*Preset, label string) {
	base, ok := a.ask(label, commonBase(sel))
	if !ok {
		return
	}
	for i, p := range sel {
		p.SetName(NumberedName(base, i+1, len(sel)))
	}
	a.pack.Dirty = true
	a.updateRows()
	a.setStatus(fmt.Sprintf("%d son(s) renommé(s). Clique « Enregistrer » pour les écrire dans le pack.", len(sel)))
}

func commonBase(sel []*Preset) string {
	if len(sel) == 0 {
		return ""
	}
	pre := []rune(CleanName(sel[0].Name()))
	for _, p := range sel[1:] {
		r := []rune(CleanName(p.Name()))
		n := 0
		for n < len(pre) && n < len(r) && pre[n] == r[n] {
			n++
		}
		pre = pre[:n]
	}
	return strings.TrimRight(strings.TrimSpace(string(pre)), "0123456789 -_")
}

// ---- dossier « Layers Keys Sounds » ----

func libConfigFile() string {
	d, err := os.UserConfigDir()
	if err != nil {
		return ""
	}
	return filepath.Join(d, "Layers Pack", "bibliotheque.txt")
}

func isDir(p string) bool {
	st, err := os.Stat(p)
	return err == nil && st.IsDir()
}

func decodeText(b []byte) string {
	if len(b) >= 2 && b[0] == 0xFF && b[1] == 0xFE {
		u := make([]uint16, 0, len(b)/2)
		for i := 2; i+1 < len(b); i += 2 {
			u = append(u, uint16(b[i])|uint16(b[i+1])<<8)
		}
		return string(utf16.Decode(u))
	}
	return strings.TrimPrefix(string(b), "\xEF\xBB\xBF")
}

func findLibrary() string {
	if f := libConfigFile(); f != "" {
		if b, err := os.ReadFile(f); err == nil {
			if d := strings.TrimSpace(string(b)); isDir(d) {
				return d
			}
		}
	}
	// le dossier choisi dans l'installateur de Layers Keys
	pd := os.Getenv("ProgramData")
	if pd == "" {
		pd = `C:\ProgramData`
	}
	dirs := []string{filepath.Join(pd, "JB Praise", "Layers Keys")}
	if d, err := os.UserConfigDir(); err == nil {
		dirs = append(dirs, filepath.Join(d, "JB Praise", "Layers Keys"), filepath.Join(d, "Layers Keys"))
	}
	for _, d := range dirs {
		if b, err := os.ReadFile(filepath.Join(d, "dossier-sons.txt")); err == nil {
			s := strings.TrimSpace(strings.Split(strings.ReplaceAll(decodeText(b), "\r", ""), "\n")[0])
			if isDir(s) {
				return filepath.Clean(s)
			}
		}
	}
	var cands []string
	if h, err := os.UserHomeDir(); err == nil {
		for _, sub := range []string{"Music", "Musique", "Documents", "Desktop", "Bureau", ""} {
			cands = append(cands, filepath.Join(h, sub, "Layers Keys Sounds"))
		}
	}
	for c := 'C'; c <= 'H'; c++ {
		cands = append(cands, string(c)+`:\Layers Keys Sounds`)
	}
	for _, c := range cands {
		if isDir(c) {
			return c
		}
	}
	return ""
}

func (a *app) libraryDir() string {
	if d := findLibrary(); d != "" {
		return d
	}
	a.msg("Dossier « Layers Keys Sounds » introuvable.\nChoisis ton dossier de sons (Layers Pack s'en souviendra).", 0x40)
	d, ok := a.folderDialog("Choisis ton dossier de sons « Layers Keys Sounds »")
	if !ok {
		return ""
	}
	if f := libConfigFile(); f != "" {
		os.MkdirAll(filepath.Dir(f), 0o755)
		os.WriteFile(f, []byte(d), 0o644)
	}
	return d
}

// ---- fenêtre principale ----

func wndProc(h uintptr, m uint32, w, l uintptr) uintptr {
	a := &A
	switch m {
	case wmPaint:
		a.paint()
		return 0
	case wmEraseBkgnd:
		return 1
	case wmSize:
		if a.list != 0 {
			a.endEdit(true)
			a.layout()
		}
		return 0
	case wmGetMinMax:
		mm := (*[10]int32)(unsafe.Pointer(l))
		mm[6], mm[7] = a.sc(980), a.sc(600) // taille minimale
		return 0
	case wmDrawItem:
		a.drawButton((*drawItem)(unsafe.Pointer(l)))
		return 1
	case wmCommand:
		if l != 0 && (w>>16) == 0 {
			a.command(int(w & 0xFFFF))
		}
		return 0
	case wmNotify:
		return a.notify((*nmhdr)(unsafe.Pointer(l)), l)
	case wmDropFiles:
		buf := make([]uint16, 32768)
		call(pDragQueryFileW, w, 0, uintptr(unsafe.Pointer(&buf[0])), uintptr(len(buf)))
		call(pDragFinish, w)
		if path := syscall.UTF16ToString(buf); path != "" && !a.busy {
			a.confirmDirty(func() { a.openPath(path) })
		}
		return 0
	case wmApp + 1:
		for {
			select {
			case f := <-a.result:
				f()
				continue
			default:
			}
			break
		}
		return 0
	case wmApp + 2: // fin du renommage dans la liste
		a.endEdit(w == 1)
		return 0
	case wmClose:
		if a.busy {
			return 0
		}
		if a.pack != nil && a.pack.Dirty {
			switch a.msg("Enregistrer les changements de « "+filepath.Base(a.pack.Path)+" » avant de quitter ?", 0x3|0x20) {
			case 6:
				a.save(func() { call(pDestroyWindow, a.hwnd) })
				return 0
			case 2:
				return 0
			}
		}
		call(pDestroyWindow, h)
		return 0
	case wmDestroy:
		call(pPlaySoundW, 0, 0, 0)
		if a.pack != nil {
			a.pack.Close()
		}
		call(pPostQuitMessage, 0)
		return 0
	}
	return call(pDefWindowProcW, h, uintptr(m), w, l)
}

func (a *app) rowBg(i int) uint32 {
	st := send(a.list, lvmGetItemState, uintptr(i), 0xF002)
	if st&0xF000 == 0x2000 || st&2 != 0 {
		return colSel
	}
	if i%2 == 1 {
		return colRowAlt
	}
	return colPanel
}

func (a *app) notify(hd *nmhdr, l uintptr) uintptr {
	if hd.hwndFrom != a.list {
		return 0
	}
	switch hd.code {
	case nmCustomDrawN:
		cd := (*nmLVCustomDraw)(unsafe.Pointer(l))
		switch cd.nmcd.stage {
		case 1: // avant tout
			return 0x20 // NOTIFYITEMDRAW
		case 0x10001: // ligne
			cd.nmcd.itemState &^= 0x1 | 0x10 // pas de surlignage bleu du système
			cd.clrTextBk = a.rowBg(int(cd.nmcd.itemSpec))
			cd.clrText = colText
			return 0x20 // NOTIFYSUBITEMDRAW
		case 0x30001: // case d'une ligne
			cd.nmcd.itemState &^= 0x1 | 0x10
			cd.clrTextBk = a.rowBg(int(cd.nmcd.itemSpec))
			switch cd.subItem {
			case 0, 2, 3:
				cd.clrText = colMuted
			case 4:
				cd.clrText = colGold
			default:
				cd.clrText = colText
			}
			return 0
		}
		return 0
	case nmDblClk:
		ia := (*nmItemActivate)(unsafe.Pointer(l))
		if ia.iItem >= 0 {
			if ia.iSubItem == 1 {
				a.beginEdit(int(ia.iItem))
			}
		}
	case nmClick:
		ia := (*nmItemActivate)(unsafe.Pointer(l))
		if ia.iItem >= 0 && ia.iSubItem == 4 {
			a.play(int(ia.iItem))
		}
	case lvnItemChanged:
		a.refreshTop()
	case lvnBeginScroll:
		a.endEdit(true)
	}
	return 0
}
