package main

// Retirer un son (preset) d'un fichier SF2/SF3 : le son disparaît du fichier, avec ses instruments et ses
// échantillons s'ils ne servent à aucun autre son (le fichier devient plus léger). Utilisé par la version JB.

import (
	"bytes"
	"encoding/binary"
	"errors"
	"os"
	"path/filepath"
)

type sfZone struct{ gens, mods [][]byte }

type sfItem struct {
	head  []byte // enregistrement d'en-tête sans l'index de zone (phdr : 38 octets, inst : 22)
	zones []sfZone
}

type sfSample struct {
	head []byte // 46 octets
	data []byte // données (et sm24 à part)
	d24  []byte
}

func u32le(b []byte) uint32    { return binary.LittleEndian.Uint32(b) }
func le16r(b []byte) uint16    { return binary.LittleEndian.Uint16(b) }
func put16(b []byte, v uint16) { binary.LittleEndian.PutUint16(b, v) }
func put32(b []byte, v uint32) { binary.LittleEndian.PutUint32(b, v) }

func riffChunks(b []byte) (out [][2][]byte) { // [id, corps]
	for p := 0; p+8 <= len(b); {
		id, n := b[p:p+4], int(u32le(b[p+4:]))
		if p+8+n > len(b) {
			n = len(b) - p - 8
		}
		out = append(out, [2][]byte{id, b[p+8 : p+8+n]})
		p += 8 + n
		if n&1 == 1 && !(p+4 <= len(b) && isChunkID(b[p:p+4])) {
			p++ // octet de remplissage (absent dans certains fichiers)
		}
	}
	return
}

func chunk2(id string, body []byte) []byte {
	var w bytes.Buffer
	w.WriteString(id)
	var n [4]byte
	put32(n[:], uint32(len(body)))
	w.Write(n[:])
	w.Write(body)
	if len(body)&1 == 1 {
		w.WriteByte(0)
	}
	return w.Bytes()
}

func list2(typ string, parts ...[]byte) []byte {
	return chunk2("LIST", append([]byte(typ), bytes.Join(parts, nil)...))
}

// sf2RemovePreset retire le son (banque, programme) du fichier. Renvoie le nombre de sons qui restent.
func sf2RemovePreset(path string, bank, prog int) (int, error) {
	b, err := os.ReadFile(path)
	if err != nil {
		return 0, err
	}
	if len(b) < 12 || string(b[0:4]) != "RIFF" || string(b[8:12]) != "sfbk" {
		return 0, errors.New("ce n'est pas un SoundFont")
	}
	var info []byte
	var smpl, sm24 []byte
	pd := map[string][]byte{}
	sf3 := false
	for _, ck := range riffChunks(b[12:]) {
		if string(ck[0]) != "LIST" || len(ck[1]) < 4 {
			continue
		}
		typ, body := string(ck[1][:4]), ck[1][4:]
		switch typ {
		case "INFO":
			info = ck[1]
			for _, s := range riffChunks(body) {
				if string(s[0]) == "ifil" && len(s[1]) >= 2 && le16r(s[1]) >= 3 {
					sf3 = true
				}
			}
		case "sdta":
			for _, s := range riffChunks(body) {
				switch string(s[0]) {
				case "smpl":
					smpl = s[1]
				case "sm24":
					sm24 = s[1]
				}
			}
		case "pdta":
			for _, s := range riffChunks(body) {
				pd[string(s[0])] = s[1]
			}
		}
	}
	for _, n := range []string{"phdr", "pbag", "pgen", "inst", "ibag", "igen", "shdr"} {
		if len(pd[n]) == 0 {
			return 0, errors.New("SoundFont incomplet")
		}
	}
	recs := func(b []byte, n int) (out [][]byte) {
		for i := 0; i+n <= len(b); i += n {
			out = append(out, b[i:i+n])
		}
		return
	}
	pbag, ibag := recs(pd["pbag"], 4), recs(pd["ibag"], 4)
	pgen, igen := recs(pd["pgen"], 4), recs(pd["igen"], 4)
	pmod, imod := recs(pd["pmod"], 10), recs(pd["imod"], 10)
	// lit presets ou instruments avec leurs zones
	items := func(hs [][]byte, bagOff int, bags, gens, mods [][]byte) ([]sfItem, error) {
		var out []sfItem
		for i := 0; i+1 < len(hs); i++ {
			b0, b1 := int(le16r(hs[i][bagOff:])), int(le16r(hs[i+1][bagOff:]))
			if b0 > b1 || b1 >= len(bags) {
				return nil, errors.New("SoundFont abîmé (zones)")
			}
			it := sfItem{head: hs[i]}
			for z := b0; z < b1; z++ {
				g0, g1 := int(le16r(bags[z])), int(le16r(bags[z+1]))
				m0, m1 := int(le16r(bags[z][2:])), int(le16r(bags[z+1][2:]))
				if g0 > g1 || g1 > len(gens) || m0 > m1 || m1 > len(mods) {
					return nil, errors.New("SoundFont abîmé (réglages)")
				}
				it.zones = append(it.zones, sfZone{gens: gens[g0:g1], mods: mods[m0:m1]})
			}
			out = append(out, it)
		}
		return out, nil
	}
	presets, err := items(recs(pd["phdr"], 38), 24, pbag, pgen, pmod)
	if err != nil {
		return 0, err
	}
	insts, err := items(recs(pd["inst"], 22), 20, ibag, igen, imod)
	if err != nil {
		return 0, err
	}
	shdr := recs(pd["shdr"], 46)
	if len(shdr) > 0 {
		shdr = shdr[:len(shdr)-1] // « EOS »
	}
	// le son à retirer
	idx := -1
	for i, p := range presets {
		if int(le16r(p.head[22:])) == bank && int(le16r(p.head[20:])) == prog {
			idx = i
			break
		}
	}
	if idx < 0 {
		return len(presets), errors.New("son introuvable dans le fichier")
	}
	presets = append(presets[:idx], presets[idx+1:]...)
	if len(presets) == 0 {
		return 0, nil // plus aucun son : le fichier entier sera effacé
	}
	// instruments et échantillons encore utilisés
	usedI := map[int]bool{}
	for _, p := range presets {
		for _, z := range p.zones {
			for _, g := range z.gens {
				if le16r(g) == 41 {
					usedI[int(le16r(g[2:]))] = true
				}
			}
		}
	}
	usedS := map[int]bool{}
	for i := range insts {
		if !usedI[i] {
			continue
		}
		for _, z := range insts[i].zones {
			for _, g := range z.gens {
				if le16r(g) == 53 {
					usedS[int(le16r(g[2:]))] = true
				}
			}
		}
	}
	for s := range usedS { // stéréo : on garde toujours les deux côtés
		if s < len(shdr) {
			if l := int(le16r(shdr[s][42:])); l < len(shdr) && le16r(shdr[s][44:])&0x8000 == 0 && le16r(shdr[s][44:])&0xf != 1 {
				usedS[l] = true
			}
		}
	}
	newI, newS := map[int]int{}, map[int]int{}
	var keptI []sfItem
	for i := range insts {
		if usedI[i] {
			newI[i] = len(keptI)
			keptI = append(keptI, insts[i])
		}
	}
	var keptS []sfSample
	unit := 2 // SF2 : 2 octets par point ; SF3 : positions en octets
	if sf3 {
		unit = 1
	}
	for i := range shdr {
		if !usedS[i] {
			continue
		}
		newS[i] = len(keptS)
		h := append([]byte(nil), shdr[i]...)
		s := sfSample{head: h}
		st, en := int(u32le(h[20:])), int(u32le(h[24:]))
		if le16r(h[44:])&0x8000 == 0 && st <= en && en*unit <= len(smpl) {
			s.data = smpl[st*unit : en*unit]
			if sm24 != nil && !sf3 && en <= len(sm24) {
				s.d24 = sm24[st:en]
			}
		}
		keptS = append(keptS, s)
	}
	// nouvelles données : échantillons à la suite, 46 points de silence après chacun (règle SF2)
	var nsmpl, n24 bytes.Buffer
	for i := range keptS {
		h := keptS[i].head
		if le16r(h[44:])&0x8000 != 0 { // échantillon en ROM : rien à copier
			continue
		}
		pos := nsmpl.Len() / unit
		oldSt := int(u32le(h[20:]))
		nsmpl.Write(keptS[i].data)
		n := len(keptS[i].data) / unit
		put32(h[20:], uint32(pos))
		put32(h[24:], uint32(pos+n))
		if !sf3 { // SF2 : boucle en positions absolues
			put32(h[28:], uint32(int(u32le(h[28:]))-oldSt+pos))
			put32(h[32:], uint32(int(u32le(h[32:]))-oldSt+pos))
			nsmpl.Write(make([]byte, 46*2))
			if sm24 != nil {
				n24.Write(keptS[i].d24)
				n24.Write(make([]byte, 46))
			}
		}
	}
	for i := range keptS { // liens stéréo renumérotés
		h := keptS[i].head
		if t := le16r(h[44:]); t&0x8000 == 0 && t&0xf != 1 {
			if l, ok := newS[int(le16r(h[42:]))]; ok {
				put16(h[42:], uint16(l))
			} else {
				put16(h[42:], 0)
				put16(h[44:], t&^0xe|1) // l'autre côté n'existe plus : mono
			}
		}
	}
	// écriture des tables
	remap := func(gens [][]byte, op uint16, m map[int]int) [][]byte {
		out := make([][]byte, len(gens))
		for i, g := range gens {
			g2 := append([]byte(nil), g...)
			if le16r(g2) == op {
				put16(g2[2:], uint16(m[int(le16r(g2[2:]))]))
			}
			out[i] = g2
		}
		return out
	}
	build := func(its []sfItem, bagOff int, op uint16, m map[int]int, eoName string, headLen int) (hd, bg, gn, md []byte) {
		var H, B, G, M bytes.Buffer
		nb, ng, nm := 0, 0, 0
		bag := func() {
			var r [4]byte
			put16(r[:], uint16(ng))
			put16(r[2:], uint16(nm))
			B.Write(r[:])
		}
		for _, it := range its {
			h := append([]byte(nil), it.head...)
			put16(h[bagOff:], uint16(nb))
			H.Write(h)
			for _, z := range it.zones {
				bag()
				for _, g := range remap(z.gens, op, m) {
					G.Write(g)
				}
				for _, x := range z.mods {
					M.Write(x)
				}
				nb++
				ng += len(z.gens)
				nm += len(z.mods)
			}
		}
		end := make([]byte, headLen)
		copy(end, eoName)
		put16(end[bagOff:], uint16(nb))
		H.Write(end)
		bag()
		G.Write(make([]byte, 4))
		M.Write(make([]byte, 10))
		return H.Bytes(), B.Bytes(), G.Bytes(), M.Bytes()
	}
	ph, pb, pg, pm := build(presets, 24, 41, newI, "EOP", 38)
	ih, ib, ig, im := build(keptI, 20, 53, newS, "EOI", 22)
	var sh bytes.Buffer
	for _, s := range keptS {
		sh.Write(s.head)
	}
	eos := make([]byte, 46)
	copy(eos, "EOS")
	sh.Write(eos)
	sdta := [][]byte{chunk2("smpl", nsmpl.Bytes())}
	if sm24 != nil && !sf3 {
		sdta = append(sdta, chunk2("sm24", n24.Bytes()))
	}
	body := bytes.Join([][]byte{
		[]byte("sfbk"),
		chunk2("LIST", info),
		list2("sdta", sdta...),
		list2("pdta", chunk2("phdr", ph), chunk2("pbag", pb), chunk2("pmod", pm), chunk2("pgen", pg),
			chunk2("inst", ih), chunk2("ibag", ib), chunk2("imod", im), chunk2("igen", ig), chunk2("shdr", sh.Bytes())),
	}, nil)
	out := chunk2("RIFF", body)
	// on écrit à côté, on vérifie, puis on remplace : jamais de fichier à moitié écrit
	tmp := filepath.Join(filepath.Dir(path), "."+filepath.Base(path)+".lk-tmp")
	if err := os.WriteFile(tmp, out, 0o644); err != nil {
		return 0, err
	}
	chk, err := OpenSF2(tmp)
	if err != nil {
		os.Remove(tmp)
		return 0, errors.New("vérification du fichier réécrit impossible : " + err.Error())
	}
	n := len(chk.Presets())
	chk.Close()
	if n != len(presets) {
		os.Remove(tmp)
		return 0, errors.New("vérification du fichier réécrit : nombre de sons inattendu")
	}
	if err := os.Rename(tmp, path); err != nil {
		os.Remove(tmp)
		return 0, err
	}
	return n, nil
}
