package main

// Écoute rapide : le son est joué (accord do-mi-sol puis do grave) dans un petit fichier WAV en mémoire.

import (
	"bytes"
	"encoding/binary"
	"errors"
	"io"
	"math"

	"minipiano/oggvorbis"
)

type gset struct {
	v                          [64]int
	keyLo, keyHi, velLo, velHi int
	inst, sample               int
	hasInst, hasSample         bool
}

func newG() *gset { return &gset{keyHi: 127, velHi: 127, inst: -1, sample: -1} }

func (g *gset) apply(gens [][]byte) {
	for _, b := range gens {
		op, amt := le16(b), int16(le16(b[2:]))
		switch op {
		case 43:
			g.keyLo, g.keyHi = int(b[2]), int(b[3])
		case 44:
			g.velLo, g.velHi = int(b[2]), int(b[3])
		case 41:
			g.hasInst, g.inst = true, int(uint16(amt))
		case 53:
			g.hasSample, g.sample = true, int(uint16(amt))
		default:
			if op < 64 {
				g.v[op] = int(amt)
				if op == 54 {
					g.v[op] = int(uint16(amt))
				}
			}
		}
	}
}

type voice struct {
	data         []float32
	rate         float64 // pas par point de sortie
	loopS, loopE int
	loop         bool
	gain, pan    float64
	start, dur   float64 // secondes
}

const outRate = 44100

func (p *Pack) samplePCM(id int, cache map[int][]float32) ([]float32, error) {
	if d, ok := cache[id]; ok {
		return d, nil
	}
	a, b, ok := p.sampleSpan(id)
	if !ok || b <= a {
		return nil, errors.New("échantillon absent")
	}
	if b-a > 64<<20 {
		b = a + 64<<20
	}
	raw := make([]byte, b-a)
	if _, err := p.f.ReadAt(raw, p.smplOff+a); err != nil && err != io.EOF {
		return nil, err
	}
	var d []float32
	if p.SF3 {
		rd, err := oggvorbis.NewReader(bytes.NewReader(raw))
		if err != nil {
			return nil, err
		}
		ch := rd.Channels()
		if ch < 1 {
			return nil, errors.New("flux illisible")
		}
		buf := make([]float32, 4096*ch)
		for {
			n, err := rd.Read(buf)
			for i := 0; i+ch <= n; i += ch {
				var s float32
				for c := 0; c < ch; c++ {
					s += buf[i+c]
				}
				d = append(d, s/float32(ch))
			}
			if err != nil || n == 0 {
				break
			}
		}
	} else {
		d = make([]float32, len(raw)/2)
		for i := range d {
			d[i] = float32(int16(le16(raw[2*i:]))) / 32768
		}
	}
	cache[id] = d
	return d, nil
}

// voices : les échantillons qui sonnent pour une note
func (p *Pack) voices(pr *Preset, key, vel int, cache map[int][]float32) []voice {
	var out []voice
	var pglob *gset
	for zi, pz := range pr.it.zones {
		pg := newG()
		if pglob != nil {
			*pg = *pglob
		}
		pg.hasInst = false
		pg.apply(pz.gens)
		if !pg.hasInst {
			if zi == 0 {
				pglob = pg
			}
			continue
		}
		if key < pg.keyLo || key > pg.keyHi || vel < pg.velLo || vel > pg.velHi || pg.inst >= len(p.insts) {
			continue
		}
		var iglob *gset
		for zj, iz := range p.insts[pg.inst].zones {
			ig := newG()
			ig.v[56] = 100
			ig.v[58] = -1
			if iglob != nil {
				*ig = *iglob
			}
			ig.hasSample = false
			ig.apply(iz.gens)
			if !ig.hasSample {
				if zj == 0 {
					iglob = ig
				}
				continue
			}
			if key < ig.keyLo || key > ig.keyHi || vel < ig.velLo || vel > ig.velHi || ig.sample >= len(p.shdr) {
				continue
			}
			data, err := p.samplePCM(ig.sample, cache)
			if err != nil || len(data) < 2 {
				continue
			}
			h := p.shdr[ig.sample]
			val := func(op int) int { return ig.v[op] + pg.v[op] }
			root := ig.v[58]
			if root < 0 || root > 127 {
				root = int(h[40])
				if root > 127 {
					root = 60
				}
			}
			scale := float64(ig.v[56])
			cents := float64(key-root)*scale + float64(val(51)*100+val(52)) + float64(int8(h[41]))
			sr := float64(le32(h[36:]))
			if sr <= 0 {
				sr = 44100
			}
			v := voice{data: data, rate: math.Pow(2, cents/1200) * sr / outRate}
			st := int64(le32(h[20:]))
			ls, le := int64(le32(h[28:]))-st, int64(le32(h[32:]))-st
			if p.SF3 {
				ls, le = int64(le32(h[28:])), int64(le32(h[32:]))
			}
			ls += int64(ig.v[2]) + int64(ig.v[45])*32768
			le += int64(ig.v[3]) + int64(ig.v[50])*32768
			if m := ig.v[54] & 3; (m == 1 || m == 3) && ls >= 0 && le <= int64(len(data)) && le-ls > 8 {
				v.loop, v.loopS, v.loopE = true, int(ls), int(le)
			}
			att := float64(val(48)) / 10 * 0.4
			if att < 0 {
				att = 0
			}
			v.gain = math.Pow(10, -att/20)
			pan := float64(val(17)) / 500
			if val(17) == 0 {
				switch le16(h[44:]) & 0xF {
				case 4:
					pan = -1
				case 2:
					pan = 1
				}
			}
			v.pan = math.Max(-1, math.Min(1, pan))
			out = append(out, v)
		}
	}
	return out
}

// Preview : WAV stéréo 16 bits (accord do majeur, puis do grave).
func (p *Pack) Preview(pr *Preset) ([]byte, error) {
	if p.f == nil {
		return nil, errors.New("pack fermé")
	}
	cache := map[int][]float32{}
	type note struct {
		key        int
		start, dur float64
	}
	notes := []note{{60, 0, 1.6}, {64, 0, 1.6}, {67, 0, 1.6}, {48, 1.9, 1.3}}
	total := 3.8
	n := int(total * outRate)
	L, R := make([]float64, n), make([]float64, n)
	any := false
	for _, nt := range notes {
		for _, v := range p.voices(pr, nt.key, 100, cache) {
			any = true
			gl, gr := v.gain*math.Sqrt((1-v.pan)/2), v.gain*math.Sqrt((1+v.pan)/2)
			s0 := int(nt.start * outRate)
			on := int(nt.dur * outRate)
			rel := int(0.35 * outRate)
			pos := 0.0
			for i := 0; i < on+rel && s0+i < n; i++ {
				ip := int(pos)
				if ip+1 >= len(v.data) {
					break
				}
				fr := pos - float64(ip)
				x := float64(v.data[ip])*(1-fr) + float64(v.data[ip+1])*fr
				env := 1.0
				if i < 64 {
					env = float64(i) / 64
				}
				if i >= on {
					env = 1 - float64(i-on)/float64(rel)
				}
				L[s0+i] += x * env * gl
				R[s0+i] += x * env * gr
				pos += v.rate
				if v.loop && pos >= float64(v.loopE) {
					pos -= float64(v.loopE - v.loopS)
				}
			}
		}
	}
	if !any {
		return nil, errors.New("ce son ne contient aucun échantillon jouable")
	}
	peak := 1e-9
	for i := range L {
		peak = math.Max(peak, math.Max(math.Abs(L[i]), math.Abs(R[i])))
	}
	g := 0.8 / peak
	if g > 4 {
		g = 4
	}
	var w bytes.Buffer
	w.WriteString("RIFF")
	binary.Write(&w, binary.LittleEndian, uint32(36+n*4))
	w.WriteString("WAVEfmt ")
	binary.Write(&w, binary.LittleEndian, []uint32{16})
	binary.Write(&w, binary.LittleEndian, []uint16{1, 2})
	binary.Write(&w, binary.LittleEndian, []uint32{outRate, outRate * 4})
	binary.Write(&w, binary.LittleEndian, []uint16{4, 16})
	w.WriteString("data")
	binary.Write(&w, binary.LittleEndian, uint32(n*4))
	pcm := make([]byte, n*4)
	cl := func(x float64) uint16 {
		x *= g * 32767
		if x > 32767 {
			x = 32767
		} else if x < -32768 {
			x = -32768
		}
		return uint16(int16(x))
	}
	for i := 0; i < n; i++ {
		put16(pcm[4*i:], cl(L[i]))
		put16(pcm[4*i+2:], cl(R[i]))
	}
	w.Write(pcm)
	return w.Bytes(), nil
}
