import UIKit

/// Toute l'interface, dessinée directement (rapide). Même disposition que la version Android :
/// en haut comme Layers Keys 1.0.1 (logo, 8 presets, TOUT ARRÊTER, connexion), au centre les 8 pistes et le général,
/// à droite le panneau LIVE (sustain, réverbération, réglages). Le Leslie est automatique dans Layers Keys.
/// Plusieurs doigts à la fois ; faders « relatifs » (poser le doigt ne fait jamais sauter le volume).
final class RemoteView: UIView {
    let st: RemoteState
    var midi: MidiOut?
    var onRename: ((Int) -> Void)?
    var onSave: (() -> Void)?

    // couleurs : les mêmes que Layers Keys (couleurs des pistes, or, fond bleu nuit)
    static func rgb(_ v: UInt32, _ a: CGFloat = 1) -> UIColor {
        UIColor(red: CGFloat((v >> 16) & 255) / 255, green: CGFloat((v >> 8) & 255) / 255, blue: CGFloat(v & 255) / 255, alpha: a)
    }
    // couleurs exactes de Layers Keys 1.0.1 (ui_draw.go : colGold, colRed, colBlue, boutons, fiches de presets, pistes)
    let BG = rgb(0x05080e), BG2 = rgb(0x0a101b), PANEL = rgb(0x16203a), PANEL2 = rgb(0x0d1424), EDGE = rgb(0x26364f)
    let GOLD = rgb(0xf2b705), GOLD_HI = rgb(0xffd23a), TEXT = rgb(0xeaeef6), TEXT2 = rgb(0x8d9ab2), TEXT3 = rgb(0xeaeef6)
    let RED = rgb(0xe03a3a), BLUE = rgb(0x38a1ff), GREEN = rgb(0x3ddc84), DARK = rgb(0x16110a), RAIL = rgb(0x070b12)
    let BTN1 = rgb(0x2b3850), BTN2 = rgb(0x172134), BTN_EDGE = rgb(0x3a4c6b)
    let PRE1 = rgb(0x1a2538), PRE2 = rgb(0x0f1625), PRE_EDGE = rgb(0x2b3b57)
    static let TRACK: [UInt32] = [0xe0b54a, 0x5b8fe6, 0x4fb889, 0xe07a6e, 0x4bb3c8, 0xe39456, 0x9a7ee0, 0xd779a6]
    let logo = UIImage(named: "logo")

    // police Jost (celle de Layers Keys), chargée depuis l'application
    static let fontsLoaded: Bool = {
        for n in ["Jost-Bold", "Jost-SemiBold"] {
            if let u = Bundle.main.url(forResource: n, withExtension: "ttf") {
                CTFontManagerRegisterFontsForURL(u as CFURL, .process, nil)
            }
        }
        return true
    }()
    static func font(_ size: CGFloat, semi: Bool = false) -> UIFont {
        _ = fontsLoaded
        return UIFont(name: semi ? "Jost-SemiBold" : "Jost-Bold", size: size) ?? UIFont.boldSystemFont(ofSize: size)
    }

    private enum Hold { case fader(Int, CGFloat, Double), hfader(CGFloat, Double), button(Int), sustain, panic }
    private var holds: [ObjectIdentifier: Hold] = [:]

    init(state: RemoteState) {
        st = state
        super.init(frame: .zero)
        isMultipleTouchEnabled = true
        backgroundColor = BG
        contentMode = .redraw
    }

    required init?(coder: NSCoder) { fatalError("non utilisé") }

    // ---------------------------------------------------------------- géométrie (zone sûre : encoche de l'iPhone)

    private var R: CGRect { bounds.inset(by: safeAreaInsets) }
    private var W: CGFloat { R.width }
    private var H: CGFloat { R.height }
    private var X0: CGFloat { R.minX }
    private var Y0: CGFloat { R.minY }
    private var top: CGFloat { Y0 + max(H * 0.13, 50) }

    // barre du haut
    private var presetW: CGFloat { (W * 0.595 - 7 * 5) / 8 }
    private func presetR(_ k: Int) -> CGRect { CGRect(x: X0 + W * 0.155 + CGFloat(k) * (presetW + 5), y: Y0 + (top - Y0) * 0.14, width: presetW, height: (top - Y0) * 0.72) }
    private var stopR: CGRect { CGRect(x: X0 + W * 0.758, y: Y0 + (top - Y0) * 0.14, width: W * 0.112, height: (top - Y0) * 0.72) }
    private var connR: CGRect { CGRect(x: X0 + W * 0.878, y: Y0 + (top - Y0) * 0.14, width: W * 0.122 - 8, height: (top - Y0) * 0.72) }

    // panneau LIVE à droite
    private var panelW: CGFloat { W * 0.19 }
    private var panelX: CGFloat { X0 + W - 8 - panelW }
    private var liveR: CGRect { CGRect(x: panelX + 10, y: top + 34, width: panelW - 20, height: (Y0 + H - top) * 0.26) }
    private var revY: CGFloat { liveR.maxY + 14 }
    private var setR: CGRect { let h = max(36, (Y0 + H - top) * 0.13); return CGRect(x: panelX + 10, y: Y0 + H - 16 - h, width: panelW - 20, height: h) }

    private var stripW: CGFloat { (panelX - 8 - X0 - 5) / 9 }
    private func stripX(_ i: Int) -> CGFloat { X0 + 5 + CGFloat(i) * stripW }
    private var btnTop: CGFloat { top + 32 }
    private var btnH: CGFloat { max(38, H * 0.10) }
    private var fadTop: CGFloat { btnTop + btnH + 10 }
    private var fadBot: CGFloat { Y0 + H - 30 }

    // ---------------------------------------------------------------- dessin

    override func draw(_ rect: CGRect) {
        if let ctx = UIGraphicsGetCurrentContext(),
           let g = CGGradient(colorsSpace: CGColorSpaceCreateDeviceRGB(), colors: [BG2.cgColor, BG.cgColor] as CFArray, locations: [0, 1]) {
            ctx.drawRadialGradient(g, startCenter: CGPoint(x: bounds.midX, y: 0), startRadius: 0,
                                   endCenter: CGPoint(x: bounds.midX, y: 0), endRadius: max(bounds.width, bounds.height) * 0.9, options: [.drawsAfterEndLocation])
        }
        drawTop()
        if st.page == 2 { drawSettings() } else { drawMixer() }
        drawPanel()
    }

    private func text(_ s: String, _ x: CGFloat, _ y: CGFloat, _ size: CGFloat, _ col: UIColor, center: Bool, maxW: CGFloat = 10000, semi: Bool = false) {
        var fs = size
        var font = RemoteView.font(fs, semi: semi)
        var w = (s as NSString).size(withAttributes: [.font: font]).width
        if w > maxW && w > 0 {
            fs = max(fs * maxW / w, 7)
            font = RemoteView.font(fs, semi: semi)
            w = (s as NSString).size(withAttributes: [.font: font]).width
        }
        let h = font.lineHeight
        let p = CGPoint(x: center ? x - w / 2 : x, y: y - h / 2)
        (s as NSString).draw(at: p, withAttributes: [.font: font, .foregroundColor: col])
    }

    private func box(_ r: CGRect, _ rad: CGFloat, _ fill: UIColor, _ edge: UIColor?) {
        let p = UIBezierPath(roundedRect: r, cornerRadius: rad)
        fill.setFill()
        p.fill()
        if let e = edge {
            e.setStroke()
            p.lineWidth = 1
            p.stroke()
        }
    }

    /// rectangle arrondi en dégradé vertical, avec halo lumineux si glow != nil
    private func grad(_ r: CGRect, _ rad: CGFloat, _ c1: UIColor, _ c2: UIColor, edge: UIColor?, glow: UIColor? = nil, lw: CGFloat = 1) {
        guard let ctx = UIGraphicsGetCurrentContext() else { return }
        let path = UIBezierPath(roundedRect: r, cornerRadius: rad)
        if let gl = glow {
            ctx.saveGState()
            ctx.setShadow(offset: .zero, blur: 14, color: gl.withAlphaComponent(0.55).cgColor)
            c2.setFill()
            path.fill()
            ctx.restoreGState()
        }
        ctx.saveGState()
        path.addClip()
        if let g = CGGradient(colorsSpace: CGColorSpaceCreateDeviceRGB(), colors: [c1.cgColor, c2.cgColor] as CFArray, locations: [0, 1]) {
            ctx.drawLinearGradient(g, start: CGPoint(x: 0, y: r.minY), end: CGPoint(x: 0, y: r.maxY), options: [])
        }
        ctx.restoreGState()
        if let e = edge {
            e.setStroke()
            path.lineWidth = lw
            path.stroke()
        }
    }

    private static func mix(_ c: UIColor, _ t: UIColor, _ k: CGFloat) -> UIColor {
        var r1: CGFloat = 0, g1: CGFloat = 0, b1: CGFloat = 0, a1: CGFloat = 0, r2: CGFloat = 0, g2: CGFloat = 0, b2: CGFloat = 0, a2: CGFloat = 0
        c.getRed(&r1, green: &g1, blue: &b1, alpha: &a1)
        t.getRed(&r2, green: &g2, blue: &b2, alpha: &a2)
        return UIColor(red: r1 + (r2 - r1) * k, green: g1 + (g2 - g1) * k, blue: b1 + (b2 - b1) * k, alpha: 1)
    }

    /// bouton comme dans Layers Keys : dégradé bleu nuit, liseré clair ; allumé = couleur pleine avec halo
    private func button(_ r: CGRect, _ label: String, _ on: Bool, _ onCol: UIColor, _ ts: CGFloat) {
        let rad = min(7, r.height * 0.3)
        if on {
            grad(r, rad, RemoteView.mix(onCol, .white, 0.25), onCol, edge: RemoteView.mix(onCol, .white, 0.45), glow: onCol)
        } else {
            grad(r, rad, BTN1, BTN2, edge: BTN_EDGE)
        }
        UIColor.white.withAlphaComponent(0.13).setFill()
        UIRectFill(CGRect(x: r.minX + 4, y: r.minY + 1, width: r.width - 8, height: 1))
        let tc: UIColor = on ? (onCol == RED ? .white : DARK) : TEXT
        text(label, r.midX, r.midY, ts, tc, center: true, maxW: r.width - 8)
    }

    private func drawTop() {
        let th = top - Y0
        RemoteView.rgb(0xf2b705, 0.2).setFill()
        UIRectFill(CGRect(x: 0, y: top - 1, width: bounds.width, height: 1))
        let ls = th * 0.56, lx = X0 + 10, ly = Y0 + (th - ls) / 2
        var tx = lx
        if let l = logo {
            UIGraphicsGetCurrentContext()?.saveGState()
            UIBezierPath(roundedRect: CGRect(x: lx, y: ly, width: ls, height: ls), cornerRadius: ls * 0.22).addClip()
            l.draw(in: CGRect(x: lx, y: ly, width: ls, height: ls))
            UIGraphicsGetCurrentContext()?.restoreGState()
            tx += ls + 7
        }
        let tw = X0 + W * 0.15 - tx - 4
        text("Layers Remote", tx, Y0 + th * 0.42, th * 0.27, GOLD_HI, center: false, maxW: tw)
        text("for Layers Keys · by JB Praise", tx, Y0 + th * 0.72, th * 0.14, TEXT2, center: false, maxW: tw, semi: true)
        // 8 fiches de presets : bleu nuit, coin replié ; la fiche choisie est dorée
        for k in 0..<8 {
            let r = presetR(k), on = st.preset == k
            grad(r, 8, on ? RemoteView.rgb(0x3a3a2a) : PRE1, on ? RemoteView.rgb(0x1a1d1a) : PRE2, edge: on ? GOLD_HI : PRE_EDGE, glow: on ? GOLD : nil, lw: on ? 2 : 1)
            let f = min(r.width, r.height) * 0.22
            let tri = UIBezierPath()
            tri.move(to: CGPoint(x: r.maxX - f - 2, y: r.minY))
            tri.addLine(to: CGPoint(x: r.maxX - 2, y: r.minY))
            tri.addLine(to: CGPoint(x: r.maxX, y: r.minY + 2))
            tri.addLine(to: CGPoint(x: r.maxX, y: r.minY + f + 2))
            tri.close()
            (on ? GOLD_HI : PRE_EDGE).setFill()
            tri.fill()
            text("P R E S E T", r.minX + 8, r.minY + r.height * 0.28, r.height * 0.15, on ? GOLD_HI : TEXT2, center: false, maxW: r.width - f - 10, semi: true)
            text("\(k + 1)", r.minX + 8, r.minY + r.height * 0.66, r.height * 0.38, on ? GOLD_HI : TEXT, center: false)
        }
        // TOUT ARRÊTER : bleu nuit, rouge à l'appui (comme dans Layers Keys)
        let sr = stopR
        grad(sr, 8, st.panicFlash ? RemoteView.rgb(0x5a1a22) : PRE1, st.panicFlash ? RemoteView.rgb(0x3a1018) : PRE2, edge: st.panicFlash ? RED : PRE_EDGE, glow: st.panicFlash ? RED : nil)
        text("TOUT ARRÊTER", sr.midX, sr.minY + sr.height * 0.38, sr.height * 0.27, TEXT, center: true, maxW: sr.width - 10)
        text("notes bloquées", sr.midX, sr.minY + sr.height * 0.72, sr.height * 0.17, TEXT2, center: true, maxW: sr.width - 10, semi: true)
        // connexion
        let ok = midi?.connected ?? false
        let col = ok ? GREEN : RED
        let r = connR, h = r.height
        grad(r, 8, ok ? RemoteView.rgb(0x0f2a1f) : RemoteView.rgb(0x2a1418), ok ? RemoteView.rgb(0x0f2a1f) : RemoteView.rgb(0x2a1418), edge: ok ? RemoteView.rgb(0x2f6b4a) : RemoteView.rgb(0x8a3040))
        col.withAlphaComponent(0.35).setFill()
        UIBezierPath(ovalIn: CGRect(x: r.minX + h * 0.32 - h * 0.15, y: r.midY - h * 0.15, width: h * 0.3, height: h * 0.3)).fill()
        col.setFill()
        UIBezierPath(ovalIn: CGRect(x: r.minX + h * 0.32 - h * 0.09, y: r.midY - h * 0.09, width: h * 0.18, height: h * 0.18)).fill()
        text(ok ? "CONNECTÉ" : "NON CONNECTÉ", r.minX + h * 0.55 + (r.width - h * 0.6) / 2, r.midY, h * 0.24, col, center: true, maxW: r.width - h * 0.65)
    }

    private func drawMixer() {
        for i in 0..<9 {
            let x = stripX(i), w = stripW - 6
            let master = i == 8
            let col = master ? GOLD : RemoteView.rgb(RemoteView.TRACK[i])
            let r = CGRect(x: x, y: top + 6, width: w, height: Y0 + H - top - 10)
            grad(r, 10, PANEL, PANEL2, edge: master ? GOLD : EDGE, glow: master ? GOLD : nil)
            // liseré de couleur en haut (couleur de la piste)
            if let ctx = UIGraphicsGetCurrentContext() {
                ctx.saveGState()
                ctx.clip(to: CGRect(x: x, y: r.minY, width: w, height: 3))
                col.setFill()
                UIBezierPath(roundedRect: r, cornerRadius: 10).fill()
                ctx.restoreGState()
            }
            if master {
                text("GÉNÉRAL", x + w / 2, top + 18, 14, GOLD_HI, center: true, maxW: w - 8)
                text("VOLUME", x + w / 2, top + 32, 9, TEXT2, center: true, maxW: w - 8, semi: true)
            } else {
                let num = "\(i + 1)"
                text(num, x + 8, top + 21, 20, st.mute[i] ? TEXT2 : col, center: false)
                let nw = (num as NSString).size(withAttributes: [.font: RemoteView.font(20)]).width
                let nx = x + 12 + nw
                text(st.names[i] + "  ✎", nx, top + 21, 11, st.mute[i] ? TEXT2 : TEXT, center: false, maxW: x + w - 4 - nx, semi: true)
                let bw = (w - 16) / 3
                button(CGRect(x: x + 4, y: btnTop, width: bw, height: btnH), "M", st.mute[i], RED, btnH * 0.42)
                button(CGRect(x: x + 8 + bw, y: btnTop, width: bw, height: btnH), "S", st.solo[i], GOLD, btnH * 0.42)
                button(CGRect(x: x + 12 + 2 * bw, y: btnTop, width: bw, height: btnH), "H", st.hold[i], BLUE, btnH * 0.42)
            }
            let v = master ? st.master : st.vol[i]
            drawFader(x + w / 2, fadTop, fadBot, w, CGFloat(v), (!master && st.mute[i]) ? RemoteView.rgb(0x5d6680) : col)
            text("\(Int((v * 100).rounded())) %", x + w / 2, Y0 + H - 16, 12, master ? GOLD_HI : TEXT3, center: true, maxW: w - 8)
        }
    }

    private func drawFader(_ cx: CGFloat, _ y0: CGFloat, _ y1: CGFloat, _ w: CGFloat, _ v: CGFloat, _ col: UIColor) {
        let gw: CGFloat = 5
        let capH = max(24, (y1 - y0) * 0.08), capW = min(w * 0.62, 64)
        let yy = y1 - capH / 2 - v * (y1 - y0 - capH)
        RAIL.setFill()
        UIBezierPath(roundedRect: CGRect(x: cx - gw / 2, y: y0, width: gw, height: y1 - y0), cornerRadius: gw / 2).fill()
        guard let ctx = UIGraphicsGetCurrentContext() else { return }
        let fy = yy + capH / 2
        if y1 - fy > 1 {
            ctx.saveGState()
            ctx.setShadow(offset: .zero, blur: 8, color: col.withAlphaComponent(0.8).cgColor)
            col.setFill()
            UIBezierPath(roundedRect: CGRect(x: cx - gw / 2, y: fy, width: gw, height: y1 - fy), cornerRadius: gw / 2).fill()
            ctx.restoreGState()
        }
        // bouton clair, comme dans Layers Keys
        let cap = CGRect(x: cx - capW / 2, y: yy - capH / 2, width: capW, height: capH)
        ctx.saveGState()
        ctx.setShadow(offset: CGSize(width: 0, height: 3), blur: 5, color: UIColor.black.withAlphaComponent(0.6).cgColor)
        RemoteView.rgb(0x9aa3b4).setFill()
        UIBezierPath(roundedRect: cap, cornerRadius: 6).fill()
        ctx.restoreGState()
        grad(cap, 6, RemoteView.rgb(0xeef1f7), RemoteView.rgb(0x9aa3b4), edge: nil)
        RemoteView.rgb(0x303a4c, 0.35).setFill()
        UIRectFill(CGRect(x: cap.minX + 6, y: yy - 0.8, width: capW - 12, height: 1.6))
    }

    // ---- panneau LIVE (à droite)

    private func drawPanel() {
        let r = CGRect(x: panelX, y: top + 6, width: panelW, height: Y0 + H - 4 - top - 6)
        grad(r, 9, PANEL, PANEL2, edge: EDGE)
        let ix = panelX + 10, iw = panelW - 20
        text("L I V E", ix, top + 20, 10, GOLD, center: false)
        button(liveR, "SUSTAIN (tenir)", st.sustain, BLUE, min(liveR.height * 0.2, 15))
        text("Réverbération", ix, revY + 8, 13, TEXT, center: false, maxW: iw * 0.7, semi: true)
        let pc = "\(Int((st.reverb * 100).rounded())) %"
        let pw = (pc as NSString).size(withAttributes: [.font: RemoteView.font(13)]).width
        text(pc, ix + iw - pw, revY + 8, 13, GOLD_HI, center: false)
        let tx0 = ix + 8, tx1 = ix + iw - 8, ty = revY + 34
        RAIL.setFill()
        UIBezierPath(roundedRect: CGRect(x: tx0, y: ty - 3, width: tx1 - tx0, height: 6), cornerRadius: 3).fill()
        let kx = tx0 + (tx1 - tx0) * CGFloat(st.reverb)
        GOLD.setFill()
        UIBezierPath(roundedRect: CGRect(x: tx0, y: ty - 3, width: kx - tx0, height: 6), cornerRadius: 3).fill()
        grad(CGRect(x: kx - 8, y: ty - 12, width: 16, height: 24), 4, RemoteView.rgb(0xeef1f7), RemoteView.rgb(0x9aa3b4), edge: GOLD)
        button(setR, st.page == 2 ? "◀  MIXEUR" : "RÉGLAGES", st.page == 2, GOLD, min(setR.height * 0.34, 14))
    }

    // ---- RÉGLAGES

    private var setRowH: CGFloat { max(42, (Y0 + H - top) / 7.5) }

    private struct SetGeo { var chanMinus, chanPlus, chanBox, mode, sendAll: CGRect; var y: CGFloat }

    private var setGeo: SetGeo {
        let x = X0 + 10, rh = setRowH, w = panelX - 10 - X0 - 10
        let y = top + 12 + rh * 2.3 + 10
        let cw = (w - 20) / 3
        return SetGeo(chanMinus: CGRect(x: x + 6, y: y + rh * 0.15, width: rh * 0.7, height: rh * 0.7),
                      chanPlus: CGRect(x: x + cw - 6 - rh * 0.7, y: y + rh * 0.15, width: rh * 0.7, height: rh * 0.7),
                      chanBox: CGRect(x: x, y: y, width: cw, height: rh),
                      mode: CGRect(x: x + cw + 10, y: y, width: cw, height: rh),
                      sendAll: CGRect(x: x + 2 * (cw + 10), y: y, width: cw, height: rh), y: y)
    }

    private func drawSettings() {
        let x = X0 + 10, rh = setRowH, w = panelX - 10 - X0 - 10
        let ts = min(rh * 0.32, 15)
        var y = top + 12
        grad(CGRect(x: x, y: y, width: w, height: rh * 2.3), 10, PANEL, PANEL2, edge: EDGE)
        text("CONNEXION (réseau MIDI Apple : Wi-Fi, partage de connexion ou câble)", x + 14, y + rh * 0.35, ts, GOLD, center: false, maxW: w - 28)
        let peers = midi?.networkPeers() ?? []
        let cables = midi?.cableDestinations() ?? []
        var st1 = "Wi-Fi : « \(midi?.sessionName ?? "") » · " + (peers.isEmpty ? "aucun ordinateur connecté" : "connecté à : " + peers.joined(separator: ", "))
        if !cables.isEmpty { st1 += " · câble / MIDI : " + cables.joined(separator: ", ") }
        text(st1, x + 14, y + rh * 0.8, ts, TEXT, center: false, maxW: w - 28)
        text("Mac : Configuration audio et MIDI > Fenêtre > Afficher le studio MIDI > Réseau > choisis l'iPhone > Se connecter.", x + 14, y + rh * 1.25, ts * 0.8, TEXT2, center: false, maxW: w - 28)
        text("Câble vers le Mac : Configuration audio et MIDI > ton iPhone > Activer.  Windows : rtpMIDI (gratuit), puis connecte l'iPhone.", x + 14, y + rh * 1.65, ts * 0.8, TEXT2, center: false, maxW: w - 28)
        text("Aucun Wi-Fi ? Active le partage de connexion de l'iPhone et connecte l'ordinateur dessus.", x + 14, y + rh * 2.0, ts * 0.8, TEXT2, center: false, maxW: w - 28)
        let g = setGeo
        y = g.y
        grad(g.chanBox, 10, PANEL, PANEL2, edge: EDGE)
        text("CANAL MIDI : \(st.channel + 1)", g.chanBox.midX, g.chanBox.midY, ts, TEXT, center: true, maxW: g.chanBox.width - rh * 1.6)
        button(g.chanMinus, "−", false, GOLD, ts * 1.3)
        button(g.chanPlus, "+", false, GOLD, ts * 1.3)
        button(g.mode, st.momentary ? "BOUTONS : MOMENTANÉS" : "BOUTONS : BASCULE", !st.momentary, BLUE, ts * 0.9)
        button(g.sendAll, "RENVOYER TOUT", false, GOLD, ts * 0.9)
        y += rh + 18
        text("Layers Keys : Paramètres > « Associer la télécommande Layers Remote ». DAW : MIDI Learn sur chaque bouton.", x, y, ts * 0.8, TEXT2, center: false, maxW: w)
        text("Touche le nom d'une piste (écran principal) pour la renommer.", x, y + 20, ts * 0.8, TEXT2, center: false, maxW: w)
    }

    // ---------------------------------------------------------------- toucher

    private func tick() { UIImpactFeedbackGenerator(style: .light).impactOccurred() }

    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { down(t) }
        setNeedsDisplay()
    }

    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { move(t) }
        setNeedsDisplay()
    }

    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { up(t) }
        setNeedsDisplay()
    }

    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) {
        for t in touches { up(t) }
        setNeedsDisplay()
    }

    private func down(_ t: UITouch) {
        let p = t.location(in: self)
        let id = ObjectIdentifier(t)
        if p.y < top {
            for k in 0..<8 where p.x >= presetR(k).minX && p.x <= presetR(k).maxX { st.choosePreset(k); tick(); onSave?(); return }
            if p.x >= stopR.minX && p.x <= stopR.maxX { holds[id] = .panic; st.panic(); tick() }
            return
        }
        if p.x >= panelX {
            if liveR.insetBy(dx: -6, dy: 0).contains(p) { holds[id] = .sustain; st.setSustain(true); tick(); return }
            if p.y >= revY && p.y <= revY + 52 { holds[id] = .hfader(p.x, st.reverb); return }
            if p.y >= setR.minY - 4 { st.page = st.page == 2 ? 0 : 2; tick(); onSave?() }
            return
        }
        switch st.page {
        case 0:
            for s in 0..<9 {
                let sx = stripX(s), w = stripW - 6
                guard p.x >= sx && p.x <= sx + w else { continue }
                if s < 8 && p.y < btnTop - 4 { onRename?(s); return }
                if s < 8 && p.y >= btnTop && p.y <= btnTop + btnH {
                    let bw = (w - 16) / 3
                    let b = max(0, min(2, Int((p.x - sx - 4) / (bw + 4))))
                    holds[id] = .button(s * 3 + b)
                    st.pressTrackButton(s, b, down: true)
                    tick()
                    return
                }
                if p.y >= fadTop - 10 {
                    holds[id] = .fader(s, p.y, s == 8 ? st.master : st.vol[s])
                }
                return
            }
        default:
            let g = setGeo
            if g.chanMinus.contains(p) || (g.chanBox.contains(p) && p.x < g.chanBox.midX) {
                st.channel = (st.channel + 15) % 16; tick(); onSave?()
            } else if g.chanPlus.contains(p) || g.chanBox.contains(p) {
                st.channel = (st.channel + 1) % 16; tick(); onSave?()
            } else if g.mode.contains(p) {
                st.momentary.toggle(); tick(); onSave?()
            } else if g.sendAll.contains(p) {
                st.sendAll(); tick()
            }
        }
    }

    private func move(_ t: UITouch) {
        let p = t.location(in: self)
        guard let h = holds[ObjectIdentifier(t)] else { return }
        switch h {
        case let .fader(s, y0, v0):
            st.setFader(s, v0 + Double((y0 - p.y) / (fadBot - fadTop)))
        case let .hfader(x0, v0):
            st.setReverb(v0 + Double((p.x - x0) / (panelW * 0.85)))
        default:
            break
        }
    }

    private func up(_ t: UITouch) {
        let id = ObjectIdentifier(t)
        guard let h = holds[id] else { return }
        switch h {
        case let .button(k): st.pressTrackButton(k / 3, k % 3, down: false)
        case .sustain: st.setSustain(false)
        case .panic: st.panicFlash = false
        case .fader, .hfader: onSave?()
        }
        holds[id] = nil
    }
}
