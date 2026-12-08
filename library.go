package main

// Bibliothèque de sons : l'utilisateur choisit UN dossier ; Layers Keys le parcourt (sous-dossiers compris),
// trouve tous les sons (SoundFont SF2 / SF3 : chaque preset est un son ; WAV / MP3 : un fichier = un son),
// les range par famille (piano, orgue, synthé, pad, strings, autres) et garde la liste dans un fichier.
//
// La liste est commune à l'application, au VST3 et à l'Audio Unit (fichier « bibliotheque.json » rangé à côté
// des réglages du logiciel) : on analyse le dossier une fois, puis les sons sont là à chaque ouverture.
// Les réglages des pads continus (pads.go) sont dans le même fichier.

import (
	"encoding/json"
	"errors"
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"sync"
	"time"
)

const (
	libVersion  = 8    // 8 : les sons muets sont retirés (nouvelle analyse automatique) ; 6 : nom du son d'abord, DX = piano électrique ; 7 : percussion Hammond = orgue, « Drum Bass » = basse
	libMaxFiles = 4000 // garde-fou : un dossier énorme (disque entier) ne doit pas bloquer le logiciel
	libMaxDepth = 8
)

// LibSound : un son trouvé dans le dossier.
type LibSound struct {
	Name string `json:"n"`
	File string `json:"f"`
	Kind string `json:"k"` // "sf2" ou "audio"
	Bank int    `json:"b,omitempty"`
	Prog int    `json:"p,omitempty"`
	Cat  int    `json:"c"`
}

func (s LibSound) src() SrcCfg {
	if s.Kind == "sf2" {
		return SrcCfg{Kind: "sf2", File: s.File, Bank: s.Bank, Prog: s.Prog, Name: s.Name}
	}
	return SrcCfg{Kind: "audio", File: s.File, Name: s.Name}
}

// Library : contenu du fichier bibliotheque.json.
type Library struct {
	Version int               `json:"version"`
	Dir     string            `json:"dir,omitempty"`     // dossier de sons choisi
	Scanned string            `json:"scanned,omitempty"` // date de la dernière analyse
	Sounds  []LibSound        `json:"sounds,omitempty"`
	Pads    PadCfg            `json:"pads"`
	Favs    []string          `json:"favs,omitempty"`   // sons favoris (★), partagés entre le logiciel et les plugins
	Setup   string            `json:"setup,omitempty"`  // dossier de l'installateur déjà analysé (pour ne le faire qu'une fois)
	Moves   map[string]int    `json:"moves,omitempty"`  // sons glissés à la main dans une autre rangée (gardé après une nouvelle analyse)
	Hidden  []string          `json:"hidden,omitempty"` // sons jetés à la corbeille : plus jamais affichés (gardé après une nouvelle analyse)
	Pending []string          `json:"pending,omitempty"`
	PendPre []string          `json:"pendingPresets,omitempty"` // version JB : sons à retirer d'un pack encore ouvert (« banque|programme|fichier »)
	Names   map[string]string `json:"names,omitempty"`          // noms donnés aux sons par l'utilisateur
	Renamed map[string]string `json:"renamed,omitempty"`        // fichiers renommés : ancien chemin → nouveau (anciens projets) // fichiers à envoyer à la corbeille de l'ordinateur (encore ouverts au moment du geste)
	rescan  bool              // à analyser de nouveau (liste d'une ancienne version)
}

// favKey : identité d'un son pour les favoris (le même fichier SF2 contient plusieurs sons)
func (s LibSound) favKey() string {
	if s.Kind == "sf2" {
		return fmt.Sprintf("sf2|%s|%d|%d", s.File, s.Bank, s.Prog)
	}
	return "audio|" + s.File
}

func (l *Library) favSet() map[string]bool {
	m := make(map[string]bool, len(l.Favs))
	for _, k := range l.Favs {
		m[k] = true
	}
	return m
}

// Le logiciel et les plugins partagent le même fichier : une bibliothèque analysée dans l'un est dans l'autre.
func libraryPath(cfgPath string) string {
	if cfgPath != "" {
		return filepath.Join(filepath.Dir(cfgPath), "bibliotheque.json")
	}
	p := filepath.Join(filepath.Dir(configPath()), "bibliotheque.json")
	// Mac : un logiciel « bac à sable » (GarageBand…) donne au plugin un dossier à part ; on lit d'abord le vrai dossier
	// de l'utilisateur, celui du logiciel autonome, quand le système le permet
	if i := strings.Index(p, "/Library/Containers/"); i > 0 {
		real := filepath.Join(p[:i], "Library", "Application Support", "LayersKeys", "bibliotheque.json")
		if f, err := os.Open(real); err == nil {
			f.Close()
			return real
		}
	}
	return p
}

func fileModTime(p string) time.Time {
	if st, err := os.Stat(p); err == nil {
		return st.ModTime()
	}
	return time.Time{}
}

func loadLibrary(path string) *Library {
	l := &Library{Version: libVersion, Pads: defaultPadCfg()}
	if b, err := os.ReadFile(path); err == nil {
		var x Library
		x.Pads = defaultPadCfg()
		if json.Unmarshal(b, &x) == nil && x.Version >= 1 && x.Version <= libVersion {
			if x.Version < 8 && x.Dir != "" { // liste faite avant le tri des sons muets : une nouvelle analyse est faite
				x.rescan = true
			}
			if x.Version != libVersion { // ancienne liste : on range à nouveau chaque son, sans relire le dossier
				x.relabel()
				x.Version = libVersion
			}
			l = &x
		}
	}
	l.sanitize()
	return l
}

func (l *Library) sanitize() {
	out := l.Sounds[:0]
	for _, s := range l.Sounds {
		if s.File == "" || (s.Kind != "sf2" && s.Kind != "audio") {
			continue
		}
		if s.Cat < 0 || s.Cat >= nCat {
			s.Cat = catOther
		}
		out = append(out, s)
	}
	l.Sounds = out
	l.Pads.sanitize()
}

var libSaveMu sync.Mutex

// saveLibrary écrit le fichier d'un coup (fichier temporaire puis renommage : jamais de fichier à moitié écrit).
func saveLibrary(path string, l *Library) error {
	libSaveMu.Lock()
	defer libSaveMu.Unlock()
	b, err := json.MarshalIndent(l, "", " ")
	if err != nil {
		return err
	}
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return err
	}
	tmp := path + ".tmp"
	if err := os.WriteFile(tmp, b, 0o644); err != nil {
		return err
	}
	return os.Rename(tmp, path)
}

func isLibFile(name string) (sf, audio bool) {
	switch strings.ToLower(filepath.Ext(name)) {
	case ".sf2", ".sf3":
		return true, false
	case ".wav", ".wave", ".mp3":
		return false, true
	}
	return false, false
}

// scanLibrary parcourt dir et renvoie tous les sons trouvés, rangés (famille, puis nom).
// progress (facultatif) reçoit le nombre de fichiers déjà lus.
func scanLibrary(dir string, progress func(files int)) ([]LibSound, error) {
	st, err := os.Stat(dir)
	if err != nil {
		return nil, err
	}
	if !st.IsDir() {
		return nil, fs.ErrInvalid
	}
	root := filepath.Clean(dir)
	var out []LibSound
	files := 0
	err = filepath.WalkDir(root, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			if d != nil && d.IsDir() && p != root {
				return filepath.SkipDir // dossier illisible : on passe au suivant
			}
			return nil
		}
		rel, _ := filepath.Rel(root, p)
		var dirs []string
		if rel != "." {
			dirs = strings.Split(filepath.Dir(rel), string(filepath.Separator))
			if len(dirs) == 1 && dirs[0] == "." {
				dirs = nil
			}
		}
		if d.IsDir() {
			if p != root && (strings.HasPrefix(d.Name(), ".") || len(dirs) >= libMaxDepth) {
				return filepath.SkipDir
			}
			return nil
		}
		if strings.HasPrefix(d.Name(), ".") || strings.HasPrefix(d.Name(), "._") {
			return nil
		}
		sf, audio := isLibFile(d.Name())
		if !sf && !audio {
			return nil
		}
		if files >= libMaxFiles {
			return filepath.SkipAll
		}
		files++
		if progress != nil {
			progress(files)
		}
		if audio {
			name := baseNoExt(p)
			out = append(out, LibSound{Name: name, File: p, Kind: "audio", Cat: libCat(name, p, false, 0, 0, 1, dirs)})
			return nil
		}
		s, err := OpenSF2(p)
		if err != nil {
			return nil // fichier abîmé : on l'ignore
		}
		prs := s.Presets()
		heard := map[int]bool{}
		kept := prs[:0]
		for _, pr := range prs {
			if s.PresetAudible(pr.Index, heard) { // les sons muets ne sont pas gardés
				kept = append(kept, pr)
			}
		}
		prs = kept
		for _, pr := range prs {
			out = append(out, LibSound{Name: pr.Name, File: p, Kind: "sf2", Bank: pr.Bank, Prog: pr.Num,
				Cat: libCat(pr.Name, p, true, pr.Bank, pr.Num, len(prs), dirs)})
		}
		s.Close()
		return nil
	})
	sortLib(out)
	return out, err
}

func sortLib(s []LibSound) {
	sort.SliceStable(s, func(a, b int) bool {
		if s[a].Cat != s[b].Cat {
			return s[a].Cat < s[b].Cat
		}
		na, nb := foldName(soundName(s[a].Name)), foldName(soundName(s[b].Name))
		if na != nb {
			return na < nb
		}
		return s[a].File < s[b].File
	})
}

// relabel recalcule la famille de chaque son (nom, fichier, dossiers) : sert quand les familles changent
func (l *Library) relabel() {
	perFile := map[string]int{} // nombre de sons dans chaque SoundFont
	for _, s := range l.Sounds {
		if s.Kind == "sf2" {
			perFile[s.File]++
		}
	}
	for i := range l.Sounds {
		s := &l.Sounds[i]
		var dirs []string
		if l.Dir != "" {
			if rel, err := filepath.Rel(l.Dir, filepath.Dir(s.File)); err == nil && rel != "." && !strings.HasPrefix(rel, "..") {
				dirs = strings.Split(rel, string(filepath.Separator))
			}
		}
		s.Cat = libCat(s.Name, s.File, s.Kind == "sf2", s.Bank, s.Prog, perFile[s.File], dirs)
	}
	sortLib(l.Sounds)
}

// byCat : les sons de chaque famille
func (l *Library) byCat() [nCat][]LibSound {
	var out [nCat][]LibSound
	hid := l.hiddenSet()
	for _, s := range l.Sounds {
		if hid[s.favKey()] {
			continue // jeté à la corbeille
		}
		if n := l.Names[s.favKey()]; n != "" {
			s.Name = n // nom choisi par l'utilisateur
		}
		if m, ok := l.Moves[s.favKey()]; ok && m >= 0 && m < nCat {
			s.Cat = m // rangée choisie à la main
		}
		out[s.Cat] = append(out[s.Cat], s)
	}
	return out
}

func (l *Library) hiddenSet() map[string]bool {
	m := make(map[string]bool, len(l.Hidden))
	for _, k := range l.Hidden {
		m[k] = true
	}
	return m
}

// libTrashSound : corbeille de la bibliothèque. Le son disparaît de la liste pour toujours (même après une nouvelle
// analyse). Quand tous les sons d'un fichier sont jetés (un WAV/MP3, ou le dernier son d'un SF2), le fichier lui-même
// part dans la Corbeille de l'ordinateur. Renvoie vrai si le fichier est supprimé de l'ordinateur.
func (u *UI) libTrashSound(s LibSound) bool {
	u.libRefresh()
	key := s.favKey()
	u.libs.mu.Lock()
	l := u.libs.lib
	if l == nil {
		u.libs.mu.Unlock()
		return false
	}
	cp := *l
	cp.Hidden = append(append([]string(nil), l.Hidden...), key)
	cp.Favs = nil
	for _, f := range l.Favs {
		if f != key {
			cp.Favs = append(cp.Favs, f)
		}
	}
	hid, whole := cp.hiddenSet(), true
	for _, o := range l.Sounds {
		if o.File == s.File && !hid[o.favKey()] {
			whole = false // le SF2 contient encore d'autres sons gardés
			break
		}
	}
	u.libs.lib = &cp
	u.libs.mu.Unlock()
	u.host.Invalidate()
	go func() {
		defer recoverLib()
		w := 0
		switch {
		case whole && s.File != "":
			w = u.libDeleteFiles([]string{s.File})
		case fullDelete && s.Kind == "sf2":
			w = u.libPurgePresets([]string{fmt.Sprintf("%d|%d|%s", s.Bank, s.Prog, s.File)})
		}
		u.libSave()
		if fullDelete { // version JB : on dit ce qui s'est vraiment passé
			if w > 0 {
				why := takePurgeErr()
				if why == "" {
					why = T("fichier bloqué")
				}
				u.Toast(Tf("« %s » NON supprimé : %s", soundName(s.Name), why))
			} else {
				u.Toast(Tf("« %s » supprimé définitivement de l'ordinateur", soundName(s.Name)))
			}
			u.host.Invalidate()
		}
	}()
	return fullDelete || (whole && s.File != "")
}

// releaseSF2 (version JB) : ferme un pack ouvert pour pouvoir le modifier. Les sons déjà chargés restent en
// mémoire et continuent de jouer ; le pack sera rouvert si on en charge un autre son.
func (u *UI) releaseSF2(p string) bool {
	if !fullDelete {
		return false
	}
	u.mu.Lock()
	defer u.mu.Unlock()
	for _, l := range u.loading {
		if l {
			return false // un chargement lit peut-être ce pack en ce moment
		}
	}
	if sf := u.sf2s[p]; sf != nil {
		delete(u.sf2s, p)
		if sf.f != nil {
			sf.Close()
		}
	}
	return true
}

func (u *UI) fileInUse(p string) bool {
	u.mu.Lock()
	_, ok := u.sf2s[p]
	u.mu.Unlock()
	return ok
}

// purgeErr : raison du dernier échec de suppression (version JB : affichée au musicien)
var purgeErr struct {
	sync.Mutex
	msg string
}

func setPurgeErr(f string, err error) {
	msg := err.Error()
	switch {
	case os.IsPermission(err):
		msg = "accès refusé (pack ouvert dans un autre logiciel, ou dossier protégé)"
	case strings.Contains(strings.ToLower(msg), "being used") || strings.Contains(msg, "utilis"):
		msg = "fichier utilisé par un autre logiciel"
	}
	purgeErr.Lock()
	purgeErr.msg = filepath.Base(f) + " : " + msg
	purgeErr.Unlock()
}

func takePurgeErr() string {
	purgeErr.Lock()
	defer purgeErr.Unlock()
	m := purgeErr.msg
	purgeErr.msg = ""
	return m
}

// trashFile : Corbeille de l'ordinateur, ou effacement définitif dans la version JB
func trashFile(p string) error {
	if fullDelete {
		return os.Remove(p)
	}
	return osTrash(p)
}

// libPurgePresets (version JB) : retire des sons de l'intérieur de leur pack SF2 (« banque|programme|fichier »).
// Un pack encore ouvert est traité au prochain démarrage ; un pack vidé est effacé.
func (u *UI) libPurgePresets(items []string) (waiting int) {
	var wait, empty []string
	done := map[string]bool{} // clés des sons retirés
	for _, it := range items {
		var bank, prog int
		parts := strings.SplitN(it, "|", 3)
		if len(parts) != 3 {
			continue
		}
		fmt.Sscan(parts[0], &bank)
		fmt.Sscan(parts[1], &prog)
		f := parts[2]
		key := LibSound{File: f, Kind: "sf2", Bank: bank, Prog: prog}.favKey()
		switch {
		case !fileExists(f):
			done[key] = true
		case u.fileInUse(f) && !u.releaseSF2(f):
			setPurgeErr(f, errors.New("un son est en train de se charger, réessaie dans un instant"))
			wait = append(wait, it)
		default:
			n, err := sf2RemovePreset(f, bank, prog)
			if err != nil {
				lklog("corbeille : son %d:%d non retiré de %s (%v)", bank, prog, f, err)
				setPurgeErr(f, err)
				if strings.Contains(err.Error(), "introuvable") {
					done[key] = true
				} else {
					wait = append(wait, it)
				}
				continue
			}
			lklog("corbeille : son %d:%d retiré du pack %s (%d restent)", bank, prog, f, n)
			done[key] = true
			if n == 0 {
				empty = append(empty, f)
			}
		}
	}
	u.libs.mu.Lock()
	if l := u.libs.lib; l != nil {
		cp := *l
		cp.Sounds = nil
		for _, s := range l.Sounds {
			if !done[s.favKey()] {
				cp.Sounds = append(cp.Sounds, s)
			}
		}
		cp.Hidden = nil
		for _, k := range l.Hidden {
			if !done[k] {
				cp.Hidden = append(cp.Hidden, k)
			}
		}
		in := map[string]bool{}
		for _, it := range items {
			in[it] = true
		}
		cp.PendPre = nil
		for _, it := range l.PendPre {
			if !in[it] {
				cp.PendPre = append(cp.PendPre, it)
			}
		}
		cp.PendPre = append(cp.PendPre, wait...)
		u.libs.lib = &cp
	}
	u.libs.mu.Unlock()
	if len(empty) > 0 {
		waiting += u.libDeleteFiles(empty)
	}
	return waiting + len(wait)
}

// libDeleteFiles : envoie les fichiers à la Corbeille de l'ordinateur. Un SF2 encore ouvert (son en cours) est
// gardé de côté et supprimé au prochain démarrage. Les sons des fichiers supprimés quittent la bibliothèque.
func (u *UI) libDeleteFiles(files []string) (waiting int) {
	gone, wait := map[string]bool{}, map[string]bool{}
	for _, f := range files {
		switch {
		case !fileExists(f):
			gone[f] = true
		case u.fileInUse(f) && !u.releaseSF2(f):
			wait[f] = true
		default:
			if err := trashFile(f); err != nil {
				lklog("corbeille : %s gardé pour plus tard (%v)", f, err)
				setPurgeErr(f, err)
				wait[f] = true
			} else {
				lklog("corbeille : fichier supprimé de l'ordinateur : %s", f)
				gone[f] = true
			}
		}
	}
	waiting = len(wait)
	u.libs.mu.Lock()
	defer u.libs.mu.Unlock()
	l := u.libs.lib
	if l == nil {
		return
	}
	cp := *l
	drop := map[string]bool{}
	cp.Sounds = nil
	for _, s := range l.Sounds {
		if gone[s.File] {
			drop[s.favKey()] = true
		} else {
			cp.Sounds = append(cp.Sounds, s)
		}
	}
	cp.Hidden = nil
	for _, k := range l.Hidden {
		if !drop[k] {
			cp.Hidden = append(cp.Hidden, k)
		}
	}
	cp.Pending = nil
	for _, f := range l.Pending {
		if !gone[f] && !wait[f] {
			cp.Pending = append(cp.Pending, f)
		}
	}
	for _, f := range files {
		if wait[f] {
			cp.Pending = append(cp.Pending, f)
		}
	}
	u.libs.lib = &cp
	return
}

// libRestoreTrash : fait revenir tous les sons jetés à la corbeille
func (u *UI) libRestoreTrash() {
	u.libRefresh()
	u.libs.mu.Lock()
	l := u.libs.lib
	if l == nil || len(l.Hidden) == 0 {
		u.libs.mu.Unlock()
		return
	}
	cp := *l
	cp.Hidden, cp.Pending, cp.PendPre = nil, nil, nil
	u.libs.lib = &cp
	u.libs.mu.Unlock()
	u.host.Invalidate()
	go func() {
		defer recoverLib()
		u.libSave()
	}()
}

// libMoveSound : range un son dans une autre rangée (glisser-déposer). Enregistré à part, comme les favoris.
func (u *UI) libMoveSound(s LibSound, k int) {
	if k < 0 || k >= nCat {
		return
	}
	u.libRefresh()
	key := s.favKey()
	u.libs.mu.Lock()
	l := u.libs.lib
	if l == nil {
		u.libs.mu.Unlock()
		return
	}
	cp := *l
	cp.Moves = make(map[string]int, len(l.Moves)+1)
	for a, b := range l.Moves {
		cp.Moves[a] = b
	}
	orig := -1
	for _, x := range l.Sounds {
		if x.favKey() == key {
			orig = x.Cat
			break
		}
	}
	if k == orig {
		delete(cp.Moves, key) // remis dans sa rangée d'origine
	} else {
		cp.Moves[key] = k
	}
	u.libs.lib = &cp
	u.libs.mu.Unlock()
	u.host.Invalidate()
	go func() {
		defer recoverLib()
		u.libSave()
	}()
}

// ---------------------------------------------------------------- côté interface

// libState : la bibliothèque chargée par l'interface, et l'analyse en cours.
type libState struct {
	mu       sync.Mutex
	lib      *Library
	path     string
	scanning bool
	files    int           // fichiers lus pendant l'analyse
	scroll   [nCat + 1]int // [0] = rangée des favoris, puis une par famille
	colOff   int           // première famille affichée (les rangées glissent)
	mod      time.Time     // date du fichier lu : s'il change (analyse faite dans le logiciel autonome), on le relit
	// glisser-déposer d'un son vers une autre rangée (interface seulement)
	drag      *LibSound
	dragFrom  int
	dragX     int
	dragY     int
	drops     []libDrop
	dragSlide time.Time
}

type libDrop struct {
	r rect
	k int
}

func (u *UI) libLoad() {
	u.libs.mu.Lock()
	u.libs.path = libraryPath(u.cfgPath)
	u.libs.lib = loadLibrary(u.libs.path)
	u.libs.lib.Pads.On = false // au démarrage, les pads attendent qu'on les rallume (pas de son surprise)
	u.libs.mod = fileModTime(u.libs.path)
	rememberUserNames(u.libs.lib)
	pend := append([]string(nil), u.libs.lib.Pending...)
	pendPre := append([]string(nil), u.libs.lib.PendPre...)
	u.libs.mu.Unlock()
	if len(pend) > 0 || len(pendPre) > 0 { // jetés pendant qu'ils jouaient : rien n'est encore ouvert, on les supprime maintenant
		go func() {
			defer recoverLib()
			if len(pendPre) > 0 {
				u.libPurgePresets(pendPre)
			}
			if len(pend) > 0 {
				u.libDeleteFiles(pend)
			}
			u.libSave()
		}()
	}
}

// libRefresh : relit la bibliothèque si le fichier a changé depuis (analyse faite dans le logiciel autonome
// pendant que le plugin était ouvert dans le DAW, ou l'inverse)
func (u *UI) libRefresh() {
	u.libs.mu.Lock()
	p, mod, busy := u.libs.path, u.libs.mod, u.libs.scanning
	u.libs.mu.Unlock()
	if p == "" || busy {
		return
	}
	if m := fileModTime(p); !m.IsZero() && m.After(mod) {
		l := loadLibrary(p)
		u.libs.mu.Lock()
		if u.libs.lib != nil {
			l.Pads.On = u.libs.lib.Pads.On
		}
		u.libs.lib, u.libs.mod = l, m
		rememberUserNames(l)
		u.libs.mu.Unlock()
		lklog("bibliothèque relue (%d sons) : %s", len(l.Sounds), p)
	}
}

// library renvoie la bibliothèque (jamais nil)
func (u *UI) library() *Library {
	u.libs.mu.Lock()
	defer u.libs.mu.Unlock()
	if u.libs.lib == nil {
		u.libs.lib = &Library{Version: libVersion, Pads: defaultPadCfg()}
	}
	return u.libs.lib
}

func (u *UI) libSave() {
	u.libs.mu.Lock()
	l, p := u.libs.lib, u.libs.path
	u.libs.mu.Unlock()
	if l == nil || p == "" {
		return
	}
	if err := saveLibrary(p, l); err != nil {
		lklog("bibliothèque : enregistrement impossible : %v", err)
		return
	}
	u.libs.mu.Lock()
	u.libs.mod = fileModTime(p)
	u.libs.mu.Unlock()
}

// libToggleFav : met un son en favori ou l'enlève. On relit d'abord le fichier (le plugin ou le logiciel
// a pu changer les favoris entre-temps), puis on enregistre à part : le jeu n'est jamais ralenti.
func (u *UI) libToggleFav(s LibSound) {
	u.libRefresh()
	key := s.favKey()
	u.libs.mu.Lock()
	l := u.libs.lib
	if l == nil {
		u.libs.mu.Unlock()
		return
	}
	cp := *l
	cp.Favs = make([]string, 0, len(l.Favs)+1)
	found := false
	for _, k := range l.Favs {
		if k == key {
			found = true
			continue
		}
		cp.Favs = append(cp.Favs, k)
	}
	if !found {
		cp.Favs = append(cp.Favs, key)
	}
	u.libs.lib = &cp
	u.libs.mu.Unlock()
	u.host.Invalidate()
	go func() {
		defer recoverLib()
		u.libSave()
	}()
}

func (u *UI) libScanning() (bool, int) {
	u.libs.mu.Lock()
	defer u.libs.mu.Unlock()
	return u.libs.scanning, u.libs.files
}

// libChooseDir : boîte « choisir un dossier », puis analyse.
func (u *UI) libChooseDir() {
	p, ok := u.host.OpenFile("folder")
	if !ok {
		return
	}
	u.libScan(p)
}

// libScan analyse dir en arrière-plan (l'interface reste utilisable), puis enregistre la liste.
func (u *UI) libScan(dir string) {
	u.libs.mu.Lock()
	if u.libs.scanning {
		u.libs.mu.Unlock()
		return
	}
	u.libs.scanning, u.libs.files = true, 0
	u.libs.mu.Unlock()
	u.Toast(T("Analyse du dossier de sons…"))
	u.host.Invalidate()
	go func() {
		defer recoverLib()
		t0 := time.Now()
		sounds, err := scanLibrary(dir, func(n int) {
			u.libs.mu.Lock()
			u.libs.files = n
			u.libs.mu.Unlock()
			if n%10 == 0 {
				u.host.Invalidate()
			}
		})
		u.libs.mu.Lock()
		u.libs.scanning = false
		if err == nil || len(sounds) > 0 {
			l := u.libs.lib
			if l == nil {
				l = &Library{Version: libVersion, Pads: defaultPadCfg()}
			}
			cp := *l
			cp.Dir, cp.Sounds, cp.Scanned = dir, sounds, time.Now().Format("2006-01-02 15:04")
			u.libs.lib = &cp
			u.libs.scroll = [nCat + 1]int{}
		}
		u.libs.mu.Unlock()
		lklog("bibliothèque : %s → %d sons en %v (erreur : %v)", dir, len(sounds), time.Since(t0).Round(time.Millisecond), err)
		if err != nil && len(sounds) == 0 {
			u.Toast(Tf("Dossier illisible : %s", fileErrText(err)))
		} else {
			u.libSave()
			u.Toast(Tf("%d sons trouvés et rangés.", len(sounds)))
		}
		u.host.Invalidate()
	}()
}

func recoverLib() {
	if r := recover(); r != nil {
		lklog("bibliothèque : erreur attrapée : %v", r)
	}
}

func dirExists(p string) bool {
	st, err := os.Stat(p)
	return err == nil && st.IsDir()
}
