package main

// Renommer un son de la bibliothèque : le nom choisi s'affiche partout (bibliothèque, pistes, presets, projets)
// et il est aussi écrit dans l'ordinateur : le fichier WAV/MP3 est renommé, et le nom est écrit dans le SF2.

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"sync"
)

// noms choisis par l'utilisateur : affichés tels quels (jamais « nettoyés » par soundName)
var userNames sync.Map

func isUserName(s string) bool { _, ok := userNames.Load(s); return ok }

func rememberUserNames(l *Library) {
	if l == nil {
		return
	}
	for _, n := range l.Names {
		userNames.Store(n, true)
	}
}

var asciiFold = strings.NewReplacer("é", "e", "è", "e", "ê", "e", "ë", "e", "à", "a", "â", "a", "ä", "a", "î", "i", "ï", "i",
	"ô", "o", "ö", "o", "ù", "u", "û", "u", "ü", "u", "ç", "c", "ñ", "n", "á", "a", "í", "i", "ó", "o", "ú", "u", "ã", "a", "õ", "o",
	"É", "E", "È", "E", "Ê", "E", "À", "A", "Â", "A", "Î", "I", "Ô", "O", "Ù", "U", "Û", "U", "Ç", "C", "Ñ", "N", "Á", "A",
	"Í", "I", "Ó", "O", "Ú", "U", "Ã", "A", "Õ", "O", "œ", "oe", "Œ", "OE", "’", "'")

// sf2PresetName : nom écrit dans le SF2 (20 octets, lettres simples pour que tous les logiciels le lisent)
func sf2PresetName(name string) [20]byte {
	var b [20]byte
	n := asciiFold.Replace(name)
	out := make([]byte, 0, 19)
	for _, r := range n {
		if r < 32 || r > 126 {
			r = '_'
		}
		if len(out) >= 19 {
			break
		}
		out = append(out, byte(r))
	}
	copy(b[:], strings.TrimSpace(string(out)))
	return b
}

// renameSF2Preset écrit le nouveau nom du son (banque, programme) dans le fichier SF2
func renameSF2Preset(path string, bank, prog int, name string) error {
	sf, err := OpenSF2(path)
	if err != nil {
		return err
	}
	idx, off := -1, sf.phdrOff
	for i := 0; i < len(sf.phdr)-1; i++ {
		if int(sf.phdr[i].bank) == bank && int(sf.phdr[i].num) == prog {
			idx = i
			break
		}
	}
	sf.Close()
	if idx < 0 || off <= 0 {
		return errors.New("son introuvable dans le SF2")
	}
	f, err := os.OpenFile(path, os.O_RDWR, 0)
	if err != nil {
		return err
	}
	b := sf2PresetName(name)
	if _, err := f.WriteAt(b[:], off+int64(idx)*38); err != nil {
		f.Close()
		return err
	}
	return f.Close()
}

// fileSafeName : nom de fichier valable sur Windows et Mac
func fileSafeName(name string) string {
	n := strings.Map(func(r rune) rune {
		if r < 32 || strings.ContainsRune(`<>:"/\|?*`, r) {
			return '-'
		}
		return r
	}, name)
	n = strings.TrimRight(strings.TrimSpace(n), ".")
	if n == "" {
		n = "Son"
	}
	return n
}

// freePath : chemin libre dans le même dossier (« Piano », puis « Piano 2 »…)
func freePath(dir, base, ext, self string) string {
	p := filepath.Join(dir, base+ext)
	for k := 2; k < 1000; k++ {
		if strings.EqualFold(p, self) {
			return p
		}
		if _, err := os.Lstat(p); err != nil {
			return p
		}
		p = filepath.Join(dir, fmt.Sprintf("%s %d%s", base, k, ext))
	}
	return p
}

// libResolve : un son dont le fichier a été renommé est retrouvé (anciens projets et presets), et il prend le nom choisi
func (u *UI) libResolve(sc SrcCfg) SrcCfg {
	if sc.Kind != "sf2" && sc.Kind != "audio" {
		return sc
	}
	u.libs.mu.Lock()
	defer u.libs.mu.Unlock()
	l := u.libs.lib
	if l == nil {
		return sc
	}
	for i := 0; i < 8 && l.Renamed[sc.File] != ""; i++ {
		if fileExists(sc.File) {
			break
		}
		sc.File = l.Renamed[sc.File]
	}
	if n := l.Names[srcKey(sc)]; n != "" {
		sc.Name = n
	}
	return sc
}

func srcKey(sc SrcCfg) string {
	return LibSound{File: sc.File, Kind: sc.Kind, Bank: sc.Bank, Prog: sc.Prog}.favKey()
}

// userNameFor : nom choisi pour ce son, s'il y en a un
func (u *UI) userNameFor(sc SrcCfg) string {
	u.libs.mu.Lock()
	defer u.libs.mu.Unlock()
	if u.libs.lib == nil {
		return ""
	}
	return u.libs.lib.Names[srcKey(sc)]
}

// libRenameSound : donne un nom au son, partout. Renvoie le message à afficher.
func (u *UI) libRenameSound(s LibSound, name string) string {
	name = cleanName(name, 28)
	if name == "" {
		return ""
	}
	u.libRefresh()
	oldKey, oldFile, newFile := s.favKey(), s.File, s.File
	u.libs.mu.Lock()
	sameFile := 0
	if l := u.libs.lib; l != nil {
		for _, o := range l.Sounds {
			if o.File == s.File {
				sameFile++
			}
		}
	}
	u.libs.mu.Unlock()
	onDisk := true
	if s.Kind == "sf2" {
		if err := renameSF2Preset(s.File, s.Bank, s.Prog, name); err != nil {
			lklog("renommer : nom non écrit dans %s (%v)", s.File, err)
			onDisk = false
		}
	}
	// le fichier prend le nom du son (WAV/MP3, ou SF2 qui ne contient que ce son et qui n'est pas en train de jouer)
	if s.Kind == "audio" || (sameFile == 1 && !u.fileInUse(s.File)) {
		ext := filepath.Ext(s.File)
		if np := freePath(filepath.Dir(s.File), fileSafeName(name), ext, s.File); np != s.File {
			if err := os.Rename(s.File, np); err != nil {
				lklog("renommer : fichier %s non renommé (%v)", s.File, err)
				onDisk = onDisk && s.Kind == "sf2"
			} else {
				newFile = np
			}
		}
	}
	userNames.Store(name, true)
	ns := s
	ns.File, ns.Name = newFile, name
	newKey := ns.favKey()
	u.libs.mu.Lock()
	if l := u.libs.lib; l != nil {
		cp := *l
		cp.Sounds = make([]LibSound, len(l.Sounds))
		for i, o := range l.Sounds {
			if o.File == oldFile {
				o.File = newFile
			}
			if o.favKey() == newKey {
				o.Name = name
			}
			cp.Sounds[i] = o
		}
		mapKey := func(k string) string {
			switch {
			case k == oldKey:
				return newKey
			case newFile == oldFile:
				return k
			case k == "audio|"+oldFile:
				return "audio|" + newFile
			case strings.HasPrefix(k, "sf2|"+oldFile+"|"): // autres sons du même SF2
				return "sf2|" + newFile + k[len("sf2|"+oldFile):]
			}
			return k
		}
		cp.Favs = make([]string, len(l.Favs))
		for i, k := range l.Favs {
			cp.Favs[i] = mapKey(k)
		}
		cp.Hidden = make([]string, len(l.Hidden))
		for i, k := range l.Hidden {
			cp.Hidden[i] = mapKey(k)
		}
		cp.Moves = map[string]int{}
		for k, v := range l.Moves {
			cp.Moves[mapKey(k)] = v
		}
		cp.Names = map[string]string{}
		for k, v := range l.Names {
			cp.Names[mapKey(k)] = v
		}
		cp.Names[newKey] = name
		if newFile != oldFile {
			cp.Renamed = map[string]string{}
			for k, v := range l.Renamed {
				if v == oldFile {
					v = newFile
				}
				cp.Renamed[k] = v
			}
			cp.Renamed[oldFile] = newFile
		}
		u.libs.lib = &cp
	}
	u.libs.mu.Unlock()
	// les pistes qui jouent ce son prennent le nouveau nom tout de suite (sans recharger le son)
	used := false
	for i := range u.srcCfg {
		sc := u.srcCfg[i]
		if sc.File != oldFile || sc.Kind != s.Kind {
			continue
		}
		u.srcCfg[i].File = newFile
		used = true
		if s.Kind == "sf2" && (sc.Bank != s.Bank || sc.Prog != s.Prog) {
			continue
		}
		u.srcCfg[i].Name = name
		if src, _, cat := u.eng.ChInfo(i); src != nil {
			u.eng.SetSource(i, src, name, cat)
		}
	}
	for i, r := range u.cfg.Recent {
		if r == oldFile {
			u.cfg.Recent[i] = newFile
		}
	}
	if used {
		u.markDirty() // le projet pointe sur le nouveau nom de fichier
	}
	u.host.Invalidate()
	go func() {
		defer recoverLib()
		u.libSave()
	}()
	if !onDisk {
		return Tf("Son renommé « %s » (dans le logiciel seulement : fichier protégé)", name)
	}
	return Tf("Son renommé « %s »", name)
}
