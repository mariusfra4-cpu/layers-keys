package main

// Sons muets : un preset SF2 sans échantillon jouable (vide, en ROM, ou rempli de silence)
// n'est pas gardé par l'analyse du dossier de sons — il n'apparaît nulle part dans le logiciel.

import "math"

// presetSampleIDs : les échantillons utilisés par un preset (sans les lire)
func (s *SF2) presetSampleIDs(index int) []int {
	if index < 0 || index >= len(s.phdr)-1 {
		return nil
	}
	ph, next := s.phdr[index], s.phdr[index+1]
	pz, err := s.zones(s.pbag, s.pgen, int(ph.bag), int(next.bag))
	if err != nil {
		return nil
	}
	var ids []int
	for _, z := range pz {
		g := newGset()
		g.apply(z)
		if !g.hasInst || g.inst < 0 || g.inst >= len(s.inst)-1 {
			continue
		}
		in, inNext := s.inst[g.inst], s.inst[g.inst+1]
		iz, err := s.zones(s.ibag, s.igen, int(in.bag), int(inNext.bag))
		if err != nil {
			continue
		}
		for _, z2 := range iz {
			gi := instDefaults()
			gi.apply(z2)
			if gi.hasSample && gi.sample >= 0 && gi.sample < len(s.shdr)-1 {
				ids = append(ids, gi.sample)
			}
		}
	}
	return ids
}

// sampleAudible : l'échantillon contient-il du son ? (lecture légère : quelques milliers de points au milieu)
func (s *SF2) sampleAudible(id int) bool {
	h := s.shdr[id]
	if h.typ&0x8000 != 0 || h.end <= h.start+8 { // échantillon en ROM (absent du fichier) ou vide
		return false
	}
	if h.typ&0x10 != 0 || s.sf3 { // SF3 compressé : on ne décode pas pendant l'analyse
		return true
	}
	total := s.smplSize / 2
	start, n := int64(h.start), int64(h.end-h.start)
	if start >= total {
		return false
	}
	if start+n > total {
		n = total - start
	}
	const probe = 4096
	from := start
	if n > probe {
		from = start + (n-probe)/2
		n = probe
	}
	buf := make([]byte, n*2)
	if _, err := s.f.ReadAt(buf, s.smplOff+from*2); err != nil && int64(len(buf)) != n*2 {
		return true // lecture impossible : dans le doute, on garde le son
	}
	peak := 0.0
	for i := 0; i+1 < len(buf); i += 2 {
		v := math.Abs(float64(int16(uint16(buf[i]) | uint16(buf[i+1])<<8)))
		if v > peak {
			peak = v
		}
	}
	return peak > 24 // au-dessus du bruit de fond
}

// PresetAudible : le preset donne-t-il un son ? cache = résultats déjà connus par échantillon (même fichier)
func (s *SF2) PresetAudible(index int, cache map[int]bool) bool {
	for _, id := range s.presetSampleIDs(index) {
		a, ok := cache[id]
		if !ok {
			a = s.sampleAudible(id)
			cache[id] = a
		}
		if a {
			return true
		}
	}
	return false
}
