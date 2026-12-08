package main

// Layers Pack : lecture et réécriture des packs SF2 / SF3.
// Le fichier n'est jamais chargé en entier : seuls les tableaux (noms, zones, en-têtes d'échantillons) sont lus,
// les échantillons sont recopiés directement du disque au moment d'enregistrer.

import (
	"bufio"
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
	"unicode/utf8"
)

type zone struct{ gens, mods [][]byte }

type item struct {
	head  []byte // phdr : 38 octets, inst : 22 octets
	zones []zone
}

// Preset : un son du pack.
type Preset struct {
	it   item
	Orig int   // numéro dans le fichier d'origine (1, 2, 3…)
	Size int64 // taille des échantillons utilisés (octets)
}

func (p *Preset) Name() string { return cstr(p.it.head[:20]) }
func (p *Preset) Prog() int    { return int(le16(p.it.head[20:])) }
func (p *Preset) Bank() int    { return int(le16(p.it.head[22:])) }

// SetName : 20 octets au plus (règle SF2), coupé proprement entre deux lettres.
func (p *Preset) SetName(s string) {
	s = strings.TrimSpace(strings.Join(strings.Fields(s), " "))
	for len(s) > 20 {
		_, n := utf8.DecodeLastRuneInString(s)
		s = s[:len(s)-n]
	}
	s = strings.TrimSpace(s)
	for i := 0; i < 20; i++ {
		p.it.head[i] = 0
	}
	copy(p.it.head[:20], s)
}

type Pack struct {
	Path    string
	f       *os.File
	SF3     bool
	info    []byte // corps du LIST INFO (commence par « INFO »)
	smplOff int64
	smplLen int64
	sm24Off int64
	sm24Len int64 // 0 : pas de sm24
	Presets []*Preset
	insts   []item
	shdr    [][]byte
	Dirty   bool
}

func le16(b []byte) uint16     { return binary.LittleEndian.Uint16(b) }
func le32(b []byte) uint32     { return binary.LittleEndian.Uint32(b) }
func put16(b []byte, v uint16) { binary.LittleEndian.PutUint16(b, v) }
func put32(b []byte, v uint32) { binary.LittleEndian.PutUint32(b, v) }
func isID(b []byte) bool {
	for _, c := range b[:4] {
		if c < 32 || c > 126 {
			return false
		}
	}
	return true
}

func cstr(b []byte) string {
	if i := bytes.IndexByte(b, 0); i >= 0 {
		b = b[:i]
	}
	s := string(b)
	if !utf8.ValidString(s) { // ancien pack en Latin-1 (é = 0xE9)
		r := make([]rune, len(b))
		for i, c := range b {
			r[i] = rune(c)
		}
		s = string(r)
	}
	return strings.TrimSpace(s)
}

type rawChunk struct {
	id       string
	off, len int64 // corps
}

// chunks lit la liste des blocs entre off et end (octet de remplissage toléré s'il manque)
func chunks(r io.ReaderAt, off, end int64) ([]rawChunk, error) {
	var out []rawChunk
	h := make([]byte, 8)
	for off+8 <= end {
		if _, err := r.ReadAt(h, off); err != nil {
			return out, err
		}
		n := int64(le32(h[4:]))
		if !isID(h) {
			break
		}
		if off+8+n > end {
			n = end - off - 8
		}
		out = append(out, rawChunk{string(h[:4]), off + 8, n})
		off += 8 + n
		if n&1 == 1 {
			nx := make([]byte, 4)
			if off+4 <= end {
				if _, err := r.ReadAt(nx, off); err == nil && isID(nx) {
					continue
				}
			}
			off++
		}
	}
	return out, nil
}

func readBody(r io.ReaderAt, c rawChunk) ([]byte, error) {
	if c.len > 256<<20 {
		return nil, errors.New("tableau trop grand : pack abîmé")
	}
	b := make([]byte, c.len)
	_, err := r.ReadAt(b, c.off)
	return b, err
}

func recs(b []byte, n int) (out [][]byte) {
	for i := 0; i+n <= len(b); i += n {
		out = append(out, append([]byte(nil), b[i:i+n]...))
	}
	return
}

// Open lit l'index d'un pack (rapide, même pour plusieurs Go).
func Open(path string) (*Pack, error) {
	f, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	p := &Pack{Path: path, f: f}
	if err := p.parse(); err != nil {
		f.Close()
		return nil, err
	}
	return p, nil
}

func (p *Pack) Close() {
	if p.f != nil {
		p.f.Close()
		p.f = nil
	}
}

func (p *Pack) parse() error {
	st, err := p.f.Stat()
	if err != nil {
		return err
	}
	size := st.Size()
	h := make([]byte, 12)
	if _, err := p.f.ReadAt(h, 0); err != nil || string(h[:4]) != "RIFF" || string(h[8:12]) != "sfbk" {
		return errors.New("ce fichier n'est pas un SoundFont SF2 / SF3")
	}
	end := 8 + int64(le32(h[4:]))
	if end > size || end < 12 {
		end = size
	}
	top, err := chunks(p.f, 12, end)
	if err != nil && len(top) == 0 {
		return err
	}
	pd := map[string][]byte{}
	for _, c := range top {
		if c.id != "LIST" || c.len < 4 {
			continue
		}
		t := make([]byte, 4)
		p.f.ReadAt(t, c.off)
		sub, _ := chunks(p.f, c.off+4, c.off+c.len)
		switch string(t) {
		case "INFO":
			if p.info, err = readBody(p.f, c); err != nil {
				return err
			}
			for _, s := range sub {
				if s.id == "ifil" && s.len >= 2 {
					b, _ := readBody(p.f, s)
					if len(b) >= 2 && le16(b) >= 3 {
						p.SF3 = true
					}
				}
			}
		case "sdta":
			for _, s := range sub {
				switch s.id {
				case "smpl":
					p.smplOff, p.smplLen = s.off, s.len
				case "sm24":
					p.sm24Off, p.sm24Len = s.off, s.len
				}
			}
		case "pdta":
			for _, s := range sub {
				b, err := readBody(p.f, s)
				if err != nil {
					return err
				}
				pd[s.id] = b
			}
		}
	}
	for _, n := range []string{"phdr", "pbag", "pgen", "inst", "ibag", "igen", "shdr"} {
		if len(pd[n]) == 0 {
			return errors.New("SoundFont incomplet ou abîmé")
		}
	}
	if p.info == nil {
		p.info = append([]byte("INFO"), chunkBytes("ifil", []byte{2, 0, 1, 0})...)
	}
	pbag, ibag := recs(pd["pbag"], 4), recs(pd["ibag"], 4)
	pgen, igen := recs(pd["pgen"], 4), recs(pd["igen"], 4)
	pmod, imod := recs(pd["pmod"], 10), recs(pd["imod"], 10)
	items := func(hs [][]byte, bagOff int, bags, gens, mods [][]byte) ([]item, error) {
		var out []item
		for i := 0; i+1 < len(hs); i++ {
			b0, b1 := int(le16(hs[i][bagOff:])), int(le16(hs[i+1][bagOff:]))
			if b0 > b1 || b1 >= len(bags) {
				return nil, errors.New("SoundFont abîmé (zones)")
			}
			it := item{head: hs[i]}
			for z := b0; z < b1; z++ {
				g0, g1 := int(le16(bags[z])), int(le16(bags[z+1]))
				m0, m1 := int(le16(bags[z][2:])), int(le16(bags[z+1][2:]))
				if m1 > len(mods) { // certains packs n'ont pas de modulateurs du tout
					m0, m1 = 0, 0
				}
				if g0 > g1 || g1 > len(gens) || m0 > m1 {
					return nil, errors.New("SoundFont abîmé (réglages)")
				}
				it.zones = append(it.zones, zone{gens: gens[g0:g1], mods: mods[m0:m1]})
			}
			out = append(out, it)
		}
		return out, nil
	}
	pr, err := items(recs(pd["phdr"], 38), 24, pbag, pgen, pmod)
	if err != nil {
		return err
	}
	if p.insts, err = items(recs(pd["inst"], 22), 20, ibag, igen, imod); err != nil {
		return err
	}
	p.shdr = recs(pd["shdr"], 46)
	if len(p.shdr) > 0 {
		p.shdr = p.shdr[:len(p.shdr)-1] // « EOS »
	}
	p.Presets = nil
	for i, it := range pr {
		ps := &Preset{it: it, Orig: i + 1}
		for s := range p.samplesOf([]*Preset{ps}) {
			ps.Size += p.sampleBytes(s)
		}
		p.Presets = append(p.Presets, ps)
	}
	return nil
}

func (p *Pack) unit() int64 {
	if p.SF3 {
		return 1
	}
	return 2
}

// échantillon dans le fichier : début et fin en octets dans smpl (ok=false s'il est en ROM ou hors du fichier)
func (p *Pack) sampleSpan(s int) (a, b int64, ok bool) {
	if s < 0 || s >= len(p.shdr) {
		return 0, 0, false
	}
	h := p.shdr[s]
	if le16(h[44:])&0x8000 != 0 {
		return 0, 0, false
	}
	st, en := int64(le32(h[20:])), int64(le32(h[24:]))
	if st > en || en*p.unit() > p.smplLen {
		return 0, 0, false
	}
	return st * p.unit(), en * p.unit(), true
}

func (p *Pack) sampleBytes(s int) int64 {
	a, b, ok := p.sampleSpan(s)
	if !ok {
		return 0
	}
	return b - a
}

func (p *Pack) instsOf(ps []*Preset) map[int]bool {
	used := map[int]bool{}
	for _, pr := range ps {
		for _, z := range pr.it.zones {
			for _, g := range z.gens {
				if le16(g) == 41 {
					used[int(le16(g[2:]))] = true
				}
			}
		}
	}
	return used
}

func (p *Pack) samplesOf(ps []*Preset) map[int]bool {
	used := map[int]bool{}
	for i := range p.instsOf(ps) {
		if i < 0 || i >= len(p.insts) {
			continue
		}
		for _, z := range p.insts[i].zones {
			for _, g := range z.gens {
				if le16(g) == 53 {
					used[int(le16(g[2:]))] = true
				}
			}
		}
	}
	for s := range used { // stéréo : les deux côtés
		if s >= 0 && s < len(p.shdr) {
			t := le16(p.shdr[s][44:])
			if l := int(le16(p.shdr[s][42:])); t&0x8000 == 0 && t&0xf != 1 && l < len(p.shdr) {
				used[l] = true
			}
		}
	}
	return used
}

func chunkBytes(id string, body []byte) []byte {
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

func hdr(id string, n int64) []byte {
	b := make([]byte, 8)
	copy(b, id)
	put32(b[4:], uint32(n))
	return b
}

// Write écrit un nouveau SF2/SF3 avec les sons choisis (dans l'ordre donné), puis le vérifie.
// Les instruments et échantillons qui ne servent plus ne sont pas recopiés : le fichier est plus léger.
func (p *Pack) Write(dst string, sel []*Preset) error {
	if len(sel) == 0 {
		return errors.New("aucun son à enregistrer")
	}
	if p.f == nil {
		return errors.New("pack fermé")
	}
	usedI, usedS := p.instsOf(sel), p.samplesOf(sel)
	newI, newS := map[int]int{}, map[int]int{}
	var keptI []item
	for i := range p.insts {
		if usedI[i] {
			newI[i] = len(keptI)
			keptI = append(keptI, p.insts[i])
		}
	}
	type smp struct {
		head []byte
		a, b int64 // octets dans l'ancien smpl
		ok   bool
	}
	var keptS []smp
	for i := range p.shdr {
		if !usedS[i] {
			continue
		}
		newS[i] = len(keptS)
		a, b, ok := p.sampleSpan(i)
		keptS = append(keptS, smp{append([]byte(nil), p.shdr[i]...), a, b, ok})
	}
	// nouvelles positions ; SF2 : 46 points de silence après chaque échantillon (règle SF2)
	u := p.unit()
	pad := int64(0)
	if !p.SF3 {
		pad = 46 * 2
	}
	has24 := p.sm24Len > 0 && !p.SF3
	var smplLen int64
	for i := range keptS {
		s := &keptS[i]
		h := s.head
		if !s.ok {
			if le16(h[44:])&0x8000 == 0 { // échantillon illisible : vide, mais le pack reste valide
				put32(h[20:], uint32(smplLen/u))
				put32(h[24:], uint32(smplLen/u))
				put32(h[28:], uint32(smplLen/u))
				put32(h[32:], uint32(smplLen/u))
			}
			continue
		}
		pos := smplLen / u
		oldSt := int64(le32(h[20:]))
		n := (s.b - s.a) / u
		put32(h[20:], uint32(pos))
		put32(h[24:], uint32(pos+n))
		if !p.SF3 { // SF2 : boucle en positions absolues
			put32(h[28:], uint32(int64(le32(h[28:]))-oldSt+pos))
			put32(h[32:], uint32(int64(le32(h[32:]))-oldSt+pos))
		}
		smplLen += s.b - s.a + pad
	}
	for i := range keptS { // liens stéréo renumérotés
		h := keptS[i].head
		if t := le16(h[44:]); t&0x8000 == 0 && t&0xf != 1 {
			if l, ok := newS[int(le16(h[42:]))]; ok {
				put16(h[42:], uint16(l))
			} else {
				put16(h[42:], 0)
				put16(h[44:], t&^0xe|1)
			}
		}
	}
	remap := func(gens [][]byte, op uint16, m map[int]int) [][]byte {
		out := make([][]byte, len(gens))
		for i, g := range gens {
			g2 := append([]byte(nil), g...)
			if le16(g2) == op {
				put16(g2[2:], uint16(m[int(le16(g2[2:]))]))
			}
			out[i] = g2
		}
		return out
	}
	build := func(its []item, bagOff int, op uint16, m map[int]int, eoName string, headLen int) (hd, bg, gn, md []byte) {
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
	items := make([]item, len(sel))
	for i, s := range sel {
		items[i] = s.it
	}
	ph, pb, pg, pm := build(items, 24, 41, newI, "EOP", 38)
	ih, ib, ig, im := build(keptI, 20, 53, newS, "EOI", 22)
	var sh bytes.Buffer
	for _, s := range keptS {
		sh.Write(s.head)
	}
	eos := make([]byte, 46)
	copy(eos, "EOS")
	sh.Write(eos)
	if len(ph)/38 > 65535 || len(ih)/22 > 65535 || len(keptS) > 65535 {
		return errors.New("pack trop grand")
	}
	pdta := bytes.Join([][]byte{[]byte("pdta"), chunkBytes("phdr", ph), chunkBytes("pbag", pb), chunkBytes("pmod", pm),
		chunkBytes("pgen", pg), chunkBytes("inst", ih), chunkBytes("ibag", ib), chunkBytes("imod", im),
		chunkBytes("igen", ig), chunkBytes("shdr", sh.Bytes())}, nil)
	info := chunkBytes("LIST", p.info)
	// tailles
	smplChunk := 8 + smplLen + smplLen&1
	sdtaLen := 4 + smplChunk
	var sm24Len int64
	if has24 {
		sm24Len = smplLen / 2
		sdtaLen += 8 + sm24Len + sm24Len&1
	}
	total := 4 + int64(len(info)) + 8 + sdtaLen + 8 + int64(len(pdta))
	if total > 0xFFFFFFF0 {
		return errors.New("le fichier dépasserait 4 Go (limite des SoundFont)")
	}
	tmp := filepath.Join(filepath.Dir(dst), "."+filepath.Base(dst)+".layerspack-tmp")
	f, err := os.Create(tmp)
	if err != nil {
		return err
	}
	fail := func(e error) error {
		f.Close()
		os.Remove(tmp)
		return e
	}
	w := bufio.NewWriterSize(f, 1<<20)
	w.Write(hdr("RIFF", total))
	w.WriteString("sfbk")
	w.Write(info)
	w.Write(hdr("LIST", sdtaLen))
	w.WriteString("sdta")
	w.Write(hdr("smpl", smplLen))
	zero := make([]byte, 92)
	for _, s := range keptS {
		if !s.ok {
			continue
		}
		if _, err := io.Copy(w, io.NewSectionReader(p.f, p.smplOff+s.a, s.b-s.a)); err != nil {
			return fail(fmt.Errorf("lecture des échantillons : %v", err))
		}
		w.Write(zero[:pad])
	}
	if smplLen&1 == 1 {
		w.WriteByte(0)
	}
	if has24 {
		w.Write(hdr("sm24", sm24Len))
		for _, s := range keptS {
			if !s.ok {
				continue
			}
			a, n := s.a/2, (s.b-s.a)/2
			var err error
			if a+n <= p.sm24Len {
				_, err = io.Copy(w, io.NewSectionReader(p.f, p.sm24Off+a, n))
			} else {
				_, err = w.Write(make([]byte, n))
			}
			if err != nil {
				return fail(err)
			}
			w.Write(zero[:46])
		}
		if sm24Len&1 == 1 {
			w.WriteByte(0)
		}
	}
	w.Write(hdr("LIST", int64(len(pdta))))
	w.Write(pdta)
	if err := w.Flush(); err != nil {
		return fail(fmt.Errorf("écriture impossible (disque plein ?) : %v", err))
	}
	if err := f.Sync(); err != nil {
		return fail(err)
	}
	if err := f.Close(); err != nil {
		os.Remove(tmp)
		return err
	}
	// vérification : le nouveau fichier se relit et contient bien les sons
	chk, err := Open(tmp)
	if err != nil {
		os.Remove(tmp)
		return fmt.Errorf("vérification impossible : %v", err)
	}
	okN := len(chk.Presets) == len(sel)
	chk.Close()
	if !okN {
		os.Remove(tmp)
		return errors.New("vérification : nombre de sons inattendu")
	}
	if sameFile(dst, p.Path) {
		return p.replaceSelf(tmp)
	}
	os.Remove(dst)
	if err := os.Rename(tmp, dst); err != nil {
		os.Remove(tmp)
		return err
	}
	return nil
}

func sameFile(a, b string) bool {
	aa, e1 := filepath.Abs(a)
	bb, e2 := filepath.Abs(b)
	return e1 == nil && e2 == nil && strings.EqualFold(aa, bb)
}

// BackupPath : copie de sécurité du pack d'origine (faite une seule fois, au premier enregistrement).
func BackupPath(path string) string {
	ext := filepath.Ext(path)
	return strings.TrimSuffix(path, ext) + " (original)" + ext
}

// replaceSelf : le pack ouvert est remplacé par tmp. L'original devient la copie de sécurité (s'il n'y en a pas encore).
func (p *Pack) replaceSelf(tmp string) error {
	p.Close()
	bak := BackupPath(p.Path)
	var err error
	if _, e := os.Stat(bak); e == nil {
		err = os.Remove(p.Path)
	} else {
		err = os.Rename(p.Path, bak)
	}
	if err == nil {
		err = os.Rename(tmp, p.Path)
	}
	if err != nil {
		os.Remove(tmp)
		if _, e := os.Stat(p.Path); e != nil { // l'original a été déplacé : on le remet
			os.Rename(bak, p.Path)
		}
	}
	f, e := os.Open(p.Path)
	if e != nil {
		if err == nil {
			err = e
		}
		return err
	}
	p.f = f
	if e := p.parse(); e != nil && err == nil {
		err = e
	}
	if err == nil {
		p.Dirty = false
	}
	return err
}

// Remove retire des sons de la liste (appliqué au fichier à « Enregistrer »).
func (p *Pack) Remove(sel map[*Preset]bool) {
	var out []*Preset
	for _, s := range p.Presets {
		if !sel[s] {
			out = append(out, s)
		}
	}
	if len(out) != len(p.Presets) {
		p.Presets = out
		p.Dirty = true
	}
}

// SafeFileName : nom de fichier valable sous Windows.
func SafeFileName(s string) string {
	s = strings.Map(func(r rune) rune {
		if strings.ContainsRune(`<>:"/\|?*`, r) || r < 32 {
			return ' '
		}
		return r
	}, s)
	s = strings.Trim(strings.Join(strings.Fields(s), " "), ". ")
	if s == "" {
		s = "Son"
	}
	return s
}

// UniquePath : « nom.sf2 », sinon « nom (2).sf2 »…
func UniquePath(dir, name, ext string) string {
	p := filepath.Join(dir, name+ext)
	for i := 2; ; i++ {
		if _, err := os.Stat(p); err != nil {
			return p
		}
		p = filepath.Join(dir, fmt.Sprintf("%s (%d)%s", name, i, ext))
	}
}

func (p *Pack) Ext() string {
	if p.SF3 {
		return ".sf3"
	}
	return ".sf2"
}

// ExtractEach : chaque son dans son propre fichier, dans dir. Renvoie le nombre de fichiers écrits.
func (p *Pack) ExtractEach(dir string, sel []*Preset) (int, error) {
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return 0, err
	}
	n := 0
	for _, s := range sel {
		dst := UniquePath(dir, SafeFileName(s.Name()), p.Ext())
		if err := p.Write(dst, []*Preset{s}); err != nil {
			return n, fmt.Errorf("« %s » : %v", s.Name(), err)
		}
		n++
	}
	return n, nil
}

func HumanSize(n int64) string {
	switch {
	case n >= 1<<30:
		return fmt.Sprintf("%.1f Go", float64(n)/(1<<30))
	case n >= 10<<20:
		return fmt.Sprintf("%d Mo", n>>20)
	case n >= 1<<20:
		return fmt.Sprintf("%.1f Mo", float64(n)/(1<<20))
	default:
		return fmt.Sprintf("%d Ko", (n+1023)>>10)
	}
}
