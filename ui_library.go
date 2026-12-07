package main

// Fenêtres de la bibliothèque de sons (« Charger un son ») et des pads continus.

import (
	"fmt"
	"math"
	"path/filepath"
	"strings"
	"time"
)

// ---------------------------------------------------------------- « Charger un son » : les sons du dossier, rangés en colonnes

func (u *UI) openSoundMenu(ch int) {
	u.libRefresh() // bibliothèque partagée avec le logiciel autonome : toujours la dernière
	u.libTrack = ch
	u.ov = &overlay{title: Tf("Choisir le son de la piste %d", ch+1), wide: true, sel: -1,
		hint: libHint()}
	u.ov.custom = u.drawLibrary
	u.host.Invalidate()
}

const libRowH = 26

const libVisCols = 6 // familles visibles à la fois dans la fenêtre des sons

const libFavCol = -1 // la rangée ★ FAVORIS (avant les familles)

// étoile à 5 branches : pleine (favori) ou contour
func drawStar(c *Canvas, cx, cy, r float64, filled bool, col uint32) {
	var px, py [10]float64
	for i := 0; i < 10; i++ {
		rr := r
		if i%2 == 1 {
			rr = r * 0.45
		}
		a := -math.Pi/2 + float64(i)*math.Pi/5
		px[i], py[i] = cx+rr*math.Cos(a), cy+rr*math.Sin(a)
	}
	for i := 0; i < 10; i++ {
		j := (i + 1) % 10
		if filled {
			c.Tri(cx, cy, px[i], py[i], px[j], py[j], col, 1)
		}
		c.Line(px[i], py[i], px[j], py[j], 1.3, col, 1)
	}
}

// crayon : renommer
func drawPencil(c *Canvas, cx, cy, r float64, col uint32) {
	c.Line(cx-r*0.75, cy+r*0.75, cx+r*0.55, cy-r*0.55, 3.2, col, 1)
	c.Line(cx+r*0.7, cy-r*0.7, cx+r*0.95, cy-r*0.95, 3.2, col, 1)
	c.Line(cx-r, cy+r, cx-r*0.75, cy+r*0.75, 1.4, col, 1)
	c.Line(cx-r*0.2, cy+r, cx+r, cy+r, 1.2, col, 1)
}

// renommer un son : case de texte, puis retour à la bibliothèque
func (u *UI) openRenameSound(ch int, s LibSound) {
	back := func() { u.openSoundMenu(ch) }
	u.promptText(T("Nom du son"), soundName(s.Name), func(n string) {
		if msg := u.libRenameSound(s, n); msg != "" {
			u.Toast(msg)
		}
		if u.ov == nil {
			back()
		}
	})
	if u.ov != nil && u.ov.input {
		u.ov.back = back
	}
}

// poubelle : couvercle, poignée et cuve avec trois traits
func drawTrash(c *Canvas, cx, cy, r float64, col uint32) {
	c.Line(cx-r, cy-r*0.75, cx+r, cy-r*0.75, 1.8, col, 1)
	c.Line(cx-r*0.35, cy-r*1.05, cx+r*0.35, cy-r*1.05, 1.8, col, 1)
	c.Line(cx-r*0.75, cy-r*0.55, cx-r*0.6, cy+r, 1.6, col, 1)
	c.Line(cx+r*0.75, cy-r*0.55, cx+r*0.6, cy+r, 1.6, col, 1)
	c.Line(cx-r*0.6, cy+r, cx+r*0.6, cy+r, 1.6, col, 1)
	for _, dx := range []float64{-0.3, 0, 0.3} {
		c.Line(cx+r*dx, cy-r*0.3, cx+r*dx, cy+r*0.7, 1.2, col, 1)
	}
}

// libPickFile : bouton « Ouvrir un fichier… » (un son hors du dossier de sons)
func (u *UI) libPickFile(ch int) {
	if p, ok := u.host.OpenFile("sound"); ok {
		u.openFileFor(ch, p)
	}
}

func (u *UI) drawLibrary(c *Canvas, r rect) {
	ch := u.libTrack
	lib := u.library()
	u.libs.mu.Lock()
	dir := lib.Dir
	cats := lib.byCat()
	nHid := len(lib.Hidden)
	sounds := 0
	for k := range cats {
		sounds += len(cats[k])
	}
	favSet := lib.favSet()
	var favs []LibSound
	if len(favSet) > 0 {
		for k := 0; k < nCat; k++ {
			for _, s := range cats[k] {
				if favSet[s.favKey()] {
					favs = append(favs, s)
				}
			}
		}
	}
	u.libs.mu.Unlock()
	scanning, nfiles := u.libScanning()

	// barre du haut
	bx := r.x
	u.button(c, "libFile", rect{bx, r.y - 6, 190, 28}, "OUVRIR UN FICHIER…", false, fontSm, func() { u.libPickFile(ch) })
	bx += 198
	u.button(c, "libNone", rect{bx, r.y - 6, 150, 28}, "VIDER LA PISTE", false, fontSm, func() {
		u.loadSource(ch, SrcCfg{})
		u.closeOverlay()
	})
	bx += 158
	dirLbl := "CHOISIR LE DOSSIER DE SONS…"
	if dir != "" {
		dirLbl = "CHANGER DE DOSSIER…"
	}
	u.button(c, "libDir", rect{bx, r.y - 6, 230, 28}, dirLbl, dir == "", fontSm, u.libChooseDir)
	bx += 238
	if dir != "" {
		u.button(c, "libRescan", rect{bx, r.y - 6, 170, 28}, "ANALYSER À NOUVEAU", false, fontSm, func() { u.libScan(dir) })
		bx += 178
	}
	info := ""
	switch {
	case scanning:
		info = Tf("Analyse… %d fichiers lus", nfiles)
	case dir != "":
		info = Tf("%d sons · %s", sounds, dir)
	}
	c.Text(r.x+380, r.y-40, r.w-380, 24, info, fontXs, colText2, 2) // sur la ligne du titre, à droite : rien ne se chevauche

	top := r.y + 32
	if dir == "" && sounds == 0 {
		// aucun dossier : explication
		c.RRect(float64(r.x), float64(top), float64(r.w), float64(r.h-40), 10, 0x0c121d, 0.5)
		drawIcon(c, icDownload, float64(r.x+r.w/2), float64(top+90), 64, colGold, 0.8)
		c.Text(r.x, top+140, r.w, 26, "Choisis ton dossier de sons", fontLg, colText, 1)
		c.Text(r.x, top+172, r.w, 20, "Layers Keys l'analyse (sous-dossiers compris) et range tout seul les pianos, orgues, synthés, pads et strings.", fontMd, colText2, 1)
		c.Text(r.x, top+196, r.w, 20, "SoundFont SF2 / SF3, WAV et MP3. La liste est enregistrée : à la prochaine ouverture, tes sons sont déjà là.", fontMd, colText2, 1)
		u.button(c, "libDirBig", rect{r.x + r.w/2 - 150, top + 236, 300, 40}, "CHOISIR LE DOSSIER DE SONS…", true, fontMdB, u.libChooseDir)
		return
	}

	// rangées : une par famille trouvée (les familles vides sont cachées), 6 à l'écran, on fait glisser pour voir les autres
	var shown []int
	if len(favs) > 0 {
		shown = append(shown, libFavCol) // ★ FAVORIS : toujours la première rangée
	}
	for k := 0; k < nCat; k++ {
		if len(cats[k]) > 0 {
			shown = append(shown, k)
		}
	}
	if len(shown) == 0 {
		for k := 0; k < nCat; k++ {
			shown = append(shown, k)
		}
	}
	nVis := len(shown)
	if nVis > libVisCols {
		nVis = libVisCols
	}
	u.libs.mu.Lock()
	off := clamp(u.libs.colOff, 0, len(shown)-nVis)
	u.libs.colOff = off
	u.libs.mu.Unlock()
	slide := func(d int) {
		u.libs.mu.Lock()
		u.libs.colOff = clamp(u.libs.colOff+d, 0, len(shown)-nVis)
		u.libs.mu.Unlock()
		u.host.Invalidate()
	}
	if len(shown) > nVis {
		ax := r.x + r.w - 88
		u.button(c, "libPrev", rect{ax, r.y - 6, 42, 28}, "◀", false, fontSm, func() { slide(-1) })
		u.button(c, "libNext", rect{ax + 46, r.y - 6, 42, 28}, "▶", false, fontSm, func() { slide(1) })
		// petite réglette : quelles familles sont à l'écran
		c.Text(r.x+r.w-300, r.y-6, 206, 28, Tf("familles %d-%d sur %d", off+1, off+nVis, len(shown)), fontXs, colText2, 2)
	}
	gap := 10
	cw := (r.w - gap*(nVis-1)) / nVis
	u.libs.drops = u.libs.drops[:0]
	listTop := top + 40
	rows := (r.y + r.h - 52 - listTop) / libRowH
	// corbeille, en bas à droite : on y glisse un son pour ne plus jamais le voir
	trash := rect{r.x + r.w - 260, r.y + r.h - 40, 260, 38}
	cur := u.srcCfg[ch]
	// la molette sur les titres fait glisser les familles
	u.reg(region{r: rect{r.x, top, r.w, 32}, id: "libheads", wheel: func(d int) { slide(-int(sgn(d))) }})
	for vi := 0; vi < nVis; vi++ {
		k := shown[off+vi]
		x := r.x + vi*(cw+gap)
		var list []LibSound
		if k == libFavCol {
			list = favs
			c.RRect(float64(x), float64(top), float64(cw), 32, 8, 0x2a2410, 1)
			c.RRectStroke(float64(x), float64(top), float64(cw), 32, 8, 1.2, colGoldDim, 1)
			drawStar(c, float64(x+20), float64(top+16), 9, true, colGoldHi)
			c.Text(x+34, top, cw-40, 32, fmt.Sprintf("%s  ·  %d", T("FAVORIS"), len(list)), fontSm, colGoldHi, 0)
		} else {
			list = cats[k]
			// titre de la colonne
			c.RRect(float64(x), float64(top), float64(cw), 32, 8, 0x162238, 0.7)
			drawIcon(c, catIcons[k], float64(x+20), float64(top+16), 18, colGold, 0.9)
			c.Text(x+34, top, cw-40, 32, fmt.Sprintf("%s  ·  %d", T(catNames[k]), len(list)), fontSm, colGold, 0)
		}
		// liste
		c.RRect(float64(x), float64(listTop-4), float64(cw), float64(rows*libRowH+8), 8, 0x0b111b, 0.5)
		u.libs.mu.Lock()
		sc := u.libs.scroll[k+1]
		if max := len(list) - rows; sc > max {
			sc = max
		}
		if sc < 0 {
			sc = 0
		}
		u.libs.scroll[k+1] = sc
		u.libs.mu.Unlock()
		colR := rect{x, listTop - 4, cw, rows*libRowH + 8}
		u.libs.drops = append(u.libs.drops, libDrop{rect{x, top, cw, listTop - 4 - top + colR.h}, k})
		u.reg(region{r: colR, id: fmt.Sprintf("libcol%d", k), down: func(int, int) {}, wheel: func(d int) {
			u.libs.mu.Lock()
			u.libs.scroll[k+1] -= d / 40
			u.libs.mu.Unlock()
			u.host.Invalidate()
		}})
		if len(list) == 0 {
			c.Text(x, listTop+8, cw, 18, "aucun son", fontXs, colText2, 1)
			continue
		}
		// la barre de défilement a son propre couloir, à droite des étoiles : elle ne les recouvre jamais
		lane := 0
		if len(list) > rows {
			lane = 12
		}
		for i := 0; i < rows && sc+i < len(list); i++ {
			s := list[sc+i]
			ry := listTop + i*libRowH
			rr := rect{x + 4, ry, cw - 8 - lane, libRowH - 2}
			on := cur.File == s.File && cur.Kind == s.Kind && (s.Kind != "sf2" || cur.Bank == s.Bank && cur.Prog == s.Prog)
			if on {
				c.RRect(float64(rr.x), float64(rr.y), float64(rr.w), float64(rr.h), 6, colGold, 1)
			} else if rr.has(u.mx, u.my) {
				c.RRect(float64(rr.x), float64(rr.y), float64(rr.w), float64(rr.h), 6, 0x22314b, 1)
			}
			fg := uint32(colText)
			if on {
				fg = colDark
			}
			hov := canRename && rr.has(u.mx, u.my) && u.libs.drag == nil
			tw := rr.w - 34
			if hov {
				tw -= 26 // place du crayon
			}
			c.TextRaw(rr.x+8, rr.y, tw, rr.h, soundName(s.Name), fontSm, fg, 0)
			// clic = charger le son ; on le garde appuyé et on le glisse vers une autre rangée = le ranger là-bas
			sx, sy := 0, 0
			from := k
			u.reg(region{r: rr, id: fmt.Sprintf("lib%d_%d", k, i), down: func(px, py int) {
				sx, sy = px, py
				u.libs.drag = nil
			}, drag: func(px, py int) {
				if u.libs.drag == nil && (px-sx)*(px-sx)+(py-sy)*(py-sy) > 100 {
					cp := s
					u.libs.drag, u.libs.dragFrom = &cp, from
				}
				if u.libs.drag != nil {
					u.libs.dragX, u.libs.dragY = px, py
					// au bord de la fenêtre : les familles cachées défilent
					if t := u.now(); t.Sub(u.libs.dragSlide) > 600*time.Millisecond {
						if px > r.x+r.w-30 {
							slide(1)
							u.libs.dragSlide = t
						} else if px < r.x+30 {
							slide(-1)
							u.libs.dragSlide = t
						}
					}
				}
			}, up: func(px, py int) {
				d := u.libs.drag
				u.libs.drag = nil
				if d == nil {
					u.loadSource(ch, s.src())
					u.addRecent(s.File)
					u.closeOverlay()
					return
				}
				if trash.has(px, py) {
					gone := u.libTrashSound(*d)
					switch {
					case fullDelete:
						u.Toast(Tf("« %s » supprimé définitivement de l'ordinateur", soundName(d.Name)))
					case gone:
						u.Toast(Tf("« %s » supprimé (fichier mis dans la Corbeille de l'ordinateur)", soundName(d.Name)))
					default:
						u.Toast(Tf("« %s » supprimé de la bibliothèque", soundName(d.Name)))
					}
					return
				}
				for _, dz := range u.libs.drops {
					if !dz.r.has(px, py) || dz.k == u.libs.dragFrom {
						continue
					}
					if dz.k == libFavCol {
						if !favSet[d.favKey()] {
							u.libToggleFav(*d)
						}
					} else {
						u.libMoveSound(*d, dz.k)
						u.Toast(Tf("« %s » rangé dans %s", soundName(d.Name), T(catNames[dz.k])))
					}
					return
				}
			}})
			// ★ : un clic met le son en favori (étoile jaune) ou l'enlève (étoile grise) ; le son ne se charge pas
			fav := favSet[s.favKey()]
			star := rect{rr.x + rr.w - 28, rr.y, 28, rr.h}
			sc := uint32(0x5d6b85)
			switch {
			case on:
				sc = colDark
			case fav:
				sc = colGoldHi
			case star.has(u.mx, u.my):
				sc = colGold
			}
			drawStar(c, float64(rr.x+rr.w-14), float64(rr.y+rr.h/2), 7, fav, sc)
			u.reg(region{r: star, id: fmt.Sprintf("libstar%d_%d", k, i), down: func(int, int) { u.libToggleFav(s) }})
			// ✎ (sous la souris) : donner un nom au son
			if hov {
				pen := rect{rr.x + rr.w - 54, rr.y, 26, rr.h}
				pc := uint32(0x8a97b0)
				if on {
					pc = colDark
				} else if pen.has(u.mx, u.my) {
					pc = colGold
				}
				drawPencil(c, float64(pen.x+13), float64(pen.y+pen.h/2), 6.5, pc)
				u.reg(region{r: pen, id: fmt.Sprintf("libpen%d_%d", k, i), down: func(int, int) { u.openRenameSound(ch, s) }})
			}
		}
		// barre de défilement de la rangée : on l'attrape et on la fait glisser ; elle grossit sous la souris
		if len(list) > rows {
			trackH := rows * libRowH
			maxS := len(list) - rows
			id := fmt.Sprintf("libbar%d", k)
			hit := rect{x + cw - 4 - lane, listTop, lane + 4, trackH}
			hot := hit.has(u.mx, u.my) || (u.active != nil && u.active.id == id)
			bw, col := 5.0, uint32(colGoldDim)
			if hot {
				bw, col = 10, colGold
			}
			bx := float64(x+cw-4) - bw
			th := math.Max(36, float64(trackH)*float64(rows)/float64(len(list)))
			ty := float64(listTop) + (float64(trackH)-th)*float64(sc)/float64(maxS)
			c.RRect(bx, float64(listTop), bw, float64(trackH), bw/2, 0x05080e, 0.9)
			c.RRect(bx, ty, bw, th, bw/2, col, 1)
			grab := 0
			place := func(py int) {
				f := float64(py-listTop-grab) / (float64(trackH) - th)
				u.libs.mu.Lock()
				u.libs.scroll[k+1] = clamp(int(math.Round(f*float64(maxS))), 0, maxS)
				u.libs.mu.Unlock()
				u.host.Invalidate()
			}
			u.reg(region{r: hit, id: id, wheel: func(d int) {
				u.libs.mu.Lock()
				u.libs.scroll[k+1] -= d / 40
				u.libs.mu.Unlock()
				u.host.Invalidate()
			}, down: func(px, py int) {
				if py >= int(ty) && py < int(ty+th) {
					grab = py - int(ty)
				} else {
					grab = int(th / 2)
				}
				place(py)
			}, drag: func(px, py int) { place(py) }})
		}
	}
	// corbeille (et retour des sons supprimés)
	dragging := u.libs.drag != nil && u.active != nil
	over := dragging && trash.has(u.libs.dragX, u.libs.dragY)
	bg, line, fg := uint32(0x121a29), uint32(0x3a4660), uint32(colText2)
	switch {
	case over:
		bg, line, fg = 0x5a1c1c, 0xff5a5a, 0xffffff
	case dragging:
		bg, line, fg = 0x2a1616, 0xd04848, 0xff8a8a
	}
	c.RRect(float64(trash.x), float64(trash.y), float64(trash.w), float64(trash.h), 9, bg, 1)
	c.RRectStroke(float64(trash.x), float64(trash.y), float64(trash.w), float64(trash.h), 9, 1.6, line, 1)
	drawTrash(c, float64(trash.x+26), float64(trash.y+trash.h/2), 9, fg)
	tl := "CORBEILLE"
	if dragging {
		tl = "LÂCHE ICI POUR SUPPRIMER"
	}
	c.Text(trash.x+44, trash.y, trash.w-52, trash.h, tl, fontSm, fg, 0)
	u.reg(region{r: trash, id: "libtrash", down: func(int, int) {
		u.Toast(T("Glisse un son sur la corbeille : il disparaît du logiciel, et son fichier part dans la Corbeille de l'ordinateur"))
	}})
	if nHid > 0 && !dragging {
		u.button(c, "libRestore", rect{trash.x - 250, trash.y + 5, 240, 28}, Tf("RESTAURER %d SON(S)", nHid), false, fontXs, u.libRestoreTrash)
	}
	// son en train d'être glissé : la rangée visée s'allume, le nom suit la souris
	if d := u.libs.drag; d != nil && u.active != nil {
		for _, dz := range u.libs.drops {
			if dz.r.has(u.libs.dragX, u.libs.dragY) && dz.k != u.libs.dragFrom {
				c.RRectStroke(float64(dz.r.x), float64(dz.r.y), float64(dz.r.w), float64(dz.r.h), 8, 2.5, colGoldHi, 1)
			}
		}
		gw := 220
		gx, gy := u.libs.dragX-gw/2, u.libs.dragY-14
		c.RRect(float64(gx), float64(gy), float64(gw), float64(libRowH), 6, colGold, 0.92)
		c.TextRaw(gx+10, gy, gw-20, libRowH, soundName(d.Name), fontSm, colDark, 0)
	} else if u.active == nil {
		u.libs.drag = nil
	}
}

// ---------------------------------------------------------------- pads continus

// bouton « PADS » de la barre du bas : ouvre la fenêtre des pads, et montre ce qui joue
func (u *UI) drawPadButton(c *Canvas, x, y int) {
	cfg := u.padCfg()
	lbl := "PADS…"
	on := false
	if cfg.On {
		on = true
		k := u.padPlaying()
		if k < 0 {
			k = cfg.Key
		}
		lbl = "PAD · " + padKeyName(u.namer, k)
	}
	u.button(c, "padOpen", rect{x, y, 170, 18}, lbl, on, fontXs, u.OpenPads)
}

func (u *UI) OpenPads() {
	u.ov = &overlay{title: T("Pads continus"), sel: -1, wide: true,
		hint: T("Une tonalité par bouton · en mode AUTO, le pad suit l'accord que tu tiens · Échap pour fermer")}
	u.ov.custom = u.drawPads
	u.host.Invalidate()
}

func (u *UI) drawPads(c *Canvas, r rect) {
	cfg := u.padCfg()
	playing, loading := u.padPlaying(), u.padLoading()
	n := cfg.count()

	// ligne du haut : marche / arrêt, mode, dossier, volume
	onLbl := "PADS ÉTEINTS"
	if cfg.On {
		onLbl = "PADS ALLUMÉS"
	}
	u.button(c, "padOn", rect{r.x, r.y - 6, 170, 32}, onLbl, cfg.On, fontMdB, u.padToggle)
	modeLbl := "MODE : SUIT LES ACCORDS"
	if cfg.Manual {
		modeLbl = "MODE : MANUEL"
	}
	u.button(c, "padMode", rect{r.x + 180, r.y - 6, 240, 32}, modeLbl, !cfg.Manual, fontSm, func() {
		u.padSet(func(p *PadCfg) { p.Manual = !p.Manual })
	})
	dirLbl := "CHOISIR LE DOSSIER DES PADS…"
	if cfg.Dir != "" {
		dirLbl = "CHANGER DE DOSSIER…"
	}
	u.button(c, "padDir", rect{r.x + 430, r.y - 6, 250, 32}, dirLbl, cfg.Dir == "", fontSm, u.padChooseDir)
	c.Text(r.x+700, r.y-6, 70, 32, "Volume", fontMd, colText, 0)
	u.slider(c, "padVol", r.x+770, r.y, 220, 20, cfg.Vol, func(v float64) {
		u.padSet(func(p *PadCfg) { p.Vol = v })
	}, 0.6)
	c.Text(r.x+996, r.y-6, 60, 32, fmt.Sprintf("%d%%", int(math.Round(cfg.Vol*100))), fontSm, colGold, 2)

	info := T("Aucun dossier choisi : choisis un dossier qui contient un pad par tonalité (majeur et mineur).")
	if cfg.Dir != "" {
		info = Tf("%d / 24 tonalités trouvées · %s", n, cfg.Dir)
	}
	c.Text(r.x, r.y+34, r.w, 18, info, fontXs, colText2, 0)

	// 24 boutons : majeur en haut, mineur en bas
	bw := (r.w - 11*8) / 12
	for row := 0; row < 2; row++ {
		y := r.y + 70 + row*120
		title := "MAJEUR"
		if row == 1 {
			title = "MINEUR"
		}
		c.Text(r.x, y, 200, 18, title, fontSm, colGold, 0)
		for pc := 0; pc < 12; pc++ {
			key := row*12 + pc
			x := r.x + pc*(bw+8)
			br := rect{x, y + 24, bw, 70}
			has := cfg.Files[key] != ""
			isOn := cfg.On && playing == key
			name := u.namer.nm(pc, sharpFamily(pc, row == 1))
			if row == 1 {
				name = u.namer.join(name, "m")
			}
			if !has {
				c.RRect(float64(br.x), float64(br.y), float64(br.w), float64(br.h), 8, 0x0e1420, 1)
				c.RRectStroke(float64(br.x), float64(br.y), float64(br.w), float64(br.h), 8, 1, 0x26324a, 1)
				c.Text(br.x, br.y+8, br.w, 26, name, fontLg, 0x4a5670, 1)
				c.Text(br.x, br.y+40, br.w, 16, "pas de pad", fontXs, 0x4a5670, 1)
				continue
			}
			u.button(c, fmt.Sprintf("padK%d", key), br, "", isOn, fontLg, func() { u.padChoose(key) })
			fg := uint32(colText)
			if isOn {
				fg = colDark
			}
			c.Text(br.x, br.y+8, br.w, 26, name, fontLg, fg, 1)
			sub := baseNoExt(filepath.Base(cfg.Files[key]))
			if loading == key {
				sub = "chargement…"
			}
			c.Text(br.x+4, br.y+40, br.w-8, 16, sub, fontXs, lerpColor(fg, 0x808080, 0.3), 1)
		}
	}
	// arrêt en fondu
	if cfg.On {
		u.button(c, "padStop", rect{r.x, r.y + 320, 200, 30}, "ARRÊT EN FONDU", false, fontSm, func() {
			u.padSet(func(p *PadCfg) { p.On = false })
			u.padStop()
		})
	}
	c.Text(r.x+210, r.y+320, r.w-210, 30,
		"Noms de fichiers reconnus : « C Major », « C# minor », « Dbm », « F#m », « Bb », « La mineur », « Sib majeur »…",
		fontXs, colText2, 0)
	_ = strings.TrimSpace
}

// ---------------------------------------------------------------- dans les Paramètres

func (u *UI) libSettingsItems() []olItem {
	lib := u.library()
	u.libs.mu.Lock()
	dir, n := lib.Dir, len(lib.Sounds)
	u.libs.mu.Unlock()
	pc := u.padCfg()
	items := []olItem{{text: T("Sons"), header: true}}
	dirTxt := T("Dossier de sons : aucun")
	sub := T("Layers Keys analyse le dossier et range les sons : piano, orgue, synthé, pad, strings")
	if dir != "" {
		dirTxt = Tf("Dossier de sons : %s", filepath.Base(dir))
		sub = Tf("%d sons rangés", n)
	}
	items = append(items, olItem{text: dirTxt, sub: sub, action: func() { u.libChooseDir(); u.OpenSettings() }})
	if dir != "" {
		items = append(items, olItem{text: T("Analyser à nouveau le dossier de sons"), sub: T("après avoir ajouté ou retiré des sons"), action: func() {
			u.libScan(dir)
			u.OpenSettings()
		}})
	}
	if !featExtras {
		return items
	}
	items = append(items, olItem{text: T("Pads continus"), header: true})
	padTxt := T("Dossier des pads : aucun")
	padSub := T("un pad par tonalité, majeur et mineur")
	if pc.Dir != "" {
		padTxt = Tf("Dossier des pads : %s", filepath.Base(pc.Dir))
		padSub = Tf("%d / 24 tonalités trouvées", pc.count())
	}
	items = append(items, olItem{text: padTxt, sub: padSub, action: func() { u.padChooseDir(); u.OpenSettings() }})
	items = append(items, olItem{text: T("Ouvrir la fenêtre des pads"), sub: T("tonalités, mode automatique, volume"), action: u.OpenPads})
	return items
}

func libHint() string {
	if canRename {
		return T("Clic = charger · ★ = favori · ✎ = renommer · glisse un son vers une autre rangée pour le ranger, ou sur la corbeille · ◀ ▶ = autres familles · Échap pour fermer")
	}
	return T("Clic = charger · ★ = favori · glisse un son vers une autre rangée pour le ranger, ou sur la corbeille · ◀ ▶ = autres familles · Échap pour fermer")
}
