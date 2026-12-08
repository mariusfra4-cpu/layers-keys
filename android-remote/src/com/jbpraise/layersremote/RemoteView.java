package com.jbpraise.layersremote;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

/**
 * Toute l'interface de la télécommande, dessinée directement (rapide, aucune mise en page Android) :
 *   - MIXEUR : 8 pistes (nom, M / S / H, fader de volume) + fader du volume général ;
 *   - LIVE : 8 presets, Leslie lent / rapide, sustain, tout arrêter, réverbération ;
 *   - RÉGLAGES : connexion USB / Wi-Fi, canal MIDI, type de boutons, renvoyer tout.
 * Plusieurs doigts à la fois (deux faders en même temps). Les faders bougent « en relatif » : poser le doigt ne fait
 * jamais sauter le volume, seul le mouvement compte (indispensable en live).
 */
public final class RemoteView extends View {
    public interface Host {
        void send(byte[] msg);
        void rename(int track);
        String usbStatus();
        String wifiStatus();
        boolean connected();
        void rescanUsb();
    }

    static final int PAGE_MIX = 0, PAGE_LIVE = 1, PAGE_SET = 2;

    // couleurs : les mêmes que Layers Keys (ui_draw.go : trackCols, or, fond bleu nuit)
    static final int BG = 0xff060a13, BG2 = 0xff14203a, PANEL = 0xff18233b, PANEL2 = 0xff0e1526, EDGE = 0xff24324d,
        GOLD = 0xffe0b54a, GOLD_HI = 0xfff3c75a, GOLD_DIM = 0xff8a6d12, TEXT = 0xffe8eefb, TEXT2 = 0xff8a97b0,
        RED = 0xffd65a5a, BLUE = 0xff4f8fe0, GREEN = 0xff46e08a, DARK = 0xff1a1205, RAIL = 0xff070b14;
    static final int[] TRACK = {0xffe0b54a, 0xff5b8fe6, 0xff4fb889, 0xffe07a6e, 0xff4bb3c8, 0xffe39456, 0xff9a7ee0, 0xffd779a6};

    final RemoteState st;
    final Host host;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF rf = new RectF();
    private float W, H, top;

    // ce que chaque doigt tient
    private static final int MAXP = 10;
    private final int[] holdKind = new int[MAXP], holdIdx = new int[MAXP];
    private final float[] holdY = new float[MAXP], holdV = new float[MAXP];
    static final int H_NONE = 0, H_FADER = 1, H_BTN = 2, H_HFADER = 3;

    public RemoteView(Context c, RemoteState st, Host host) {
        super(c);
        this.st = st;
        this.host = host;
        setHapticFeedbackEnabled(true);
        Typeface tf;
        try { tf = Typeface.createFromAsset(c.getAssets(), "jost700.ttf"); } catch (Exception e) { tf = Typeface.create(Typeface.DEFAULT, Typeface.BOLD); }
        bold = tf;
        try { semi = Typeface.createFromAsset(c.getAssets(), "jost600.ttf"); } catch (Exception e) { semi = tf; }
        p.setTypeface(bold);
        try { logo = android.graphics.BitmapFactory.decodeResource(c.getResources(), c.getResources().getIdentifier("ic_launcher", "drawable", c.getPackageName())); } catch (Exception e) { logo = null; }
    }

    private Typeface bold, semi;
    private android.graphics.Bitmap logo;

    // ---------------------------------------------------------------- dessin

    @Override protected void onDraw(Canvas c) {
        W = getWidth();
        H = getHeight();
        top = Math.max(H * 0.12f, dp(52));
        p.setShader(new android.graphics.RadialGradient(W / 2, 0, Math.max(W, H) * 0.9f, BG2, BG, Shader.TileMode.CLAMP));
        c.drawRect(0, 0, W, H, p);
        p.setShader(null);
        drawTop(c);
        switch (st.page) {
            case PAGE_MIX: drawMixer(c); break;
            case PAGE_LIVE: drawLive(c); break;
            default: drawSettings(c);
        }
    }

    float dp(float v) { return v * getResources().getDisplayMetrics().density; }

    private void text(Canvas c, String s, float cx, float cy, float size, int col, boolean center) {
        p.setTextSize(size);
        p.setColor(col);
        p.setShader(null);
        p.setTextAlign(center ? Paint.Align.CENTER : Paint.Align.LEFT);
        Paint.FontMetrics fm = p.getFontMetrics();
        c.drawText(s, cx, cy - (fm.ascent + fm.descent) / 2, p);
    }

    // texte qui tient dans une largeur (réduit au besoin)
    private void textFit(Canvas c, String s, float cx, float cy, float size, float maxW, int col) {
        p.setTextSize(size);
        float w = p.measureText(s);
        if (w > maxW && w > 0) size = Math.max(size * maxW / w, dp(8));
        text(c, s, cx, cy, size, col, true);
    }

    private void box(Canvas c, float x, float y, float w, float h, float r, int fill, int edge) {
        rf.set(x, y, x + w, y + h);
        p.setShader(null);
        p.setStyle(Paint.Style.FILL);
        p.setColor(fill);
        c.drawRoundRect(rf, r, r, p);
        if (edge != 0) {
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(dp(1));
            p.setColor(edge);
            c.drawRoundRect(rf, r, r, p);
            p.setStyle(Paint.Style.FILL);
        }
    }

    private void button(Canvas c, float x, float y, float w, float h, String label, boolean on, int onCol, float ts) {
        rf.set(x, y, x + w, y + h);
        float r = Math.min(dp(9), h * 0.3f);
        p.setStyle(Paint.Style.FILL);
        if (on) {
            glow(c, rf, r, onCol);
            p.setAlpha(255);
            p.setShader(new LinearGradient(0, y, 0, y + h, lighter(onCol), darker(onCol), Shader.TileMode.CLAMP));
            c.drawRoundRect(rf, r, r, p);
            p.setShader(null);
            stroke(c, rf, r, lighter(onCol));
        } else {
            p.setAlpha(255);
            p.setShader(new LinearGradient(0, y, 0, y + h, 0xff1d2a45, 0xff141d31, Shader.TileMode.CLAMP));
            c.drawRoundRect(rf, r, r, p);
            p.setShader(null);
            stroke(c, rf, r, 0xff2a3a58);
        }
        int tc = on ? (onCol == GOLD || onCol == GOLD_HI ? DARK : 0xffffffff) : 0xffc9d4ea;
        textFit(c, label, x + w / 2, y + h / 2, ts, w - dp(8), tc);
    }

    private void stroke(Canvas c, RectF r, float rad, int col) {
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(dp(1));
        p.setColor(col);
        c.drawRoundRect(r, rad, rad, p);
        p.setStyle(Paint.Style.FILL);
    }

    // halo lumineux autour d'un élément allumé (comme les boutons dorés de Layers Keys)
    private final RectF gr = new RectF();
    private void glow(Canvas c, RectF r, float rad, int col) {
        for (int k = 3; k >= 1; k--) {
            float e = dp(2.2f) * k;
            gr.set(r.left - e, r.top - e, r.right + e, r.bottom + e);
            p.setColor((col & 0xffffff) | ((22 + (3 - k) * 14) << 24));
            c.drawRoundRect(gr, rad + e, rad + e, p);
        }
        p.setColor(0xff000000); // opaque à nouveau : le dégradé qui suit ne doit pas être transparent
    }

    static int darker(int col) {
        int r = (col >> 16) & 255, g = (col >> 8) & 255, b = col & 255;
        r = r * 4 / 5; g = g * 4 / 5; b = b * 4 / 5;
        return 0xff000000 | (r << 16) | (g << 8) | b;
    }

    static int lighter(int col) {
        int r = (col >> 16) & 255, g = (col >> 8) & 255, b = col & 255;
        r = r + (255 - r) / 4; g = g + (255 - g) / 4; b = b + (255 - b) / 4;
        return 0xff000000 | (r << 16) | (g << 8) | b;
    }

    // onglets : x de départ et largeur
    private float tabX(int i) { return W * 0.30f + i * (W * 0.15f + dp(8)); }
    private float tabW() { return W * 0.15f; }

    private void drawTop(Canvas c) {
        p.setColor(0x40e0b54a);
        c.drawRect(0, top - dp(1), W, top, p);
        float ls = top * 0.62f, lx = dp(12), ly = (top - ls) / 2;
        if (logo != null) {
            rf.set(lx, ly, lx + ls, ly + ls);
            c.drawBitmap(logo, null, rf, p);
        }
        float tx = lx + (logo != null ? ls + dp(8) : 0);
        p.setTypeface(bold);
        text(c, "Layers Remote", tx, top * 0.40f, top * 0.34f, GOLD_HI, false);
        p.setTypeface(semi);
        text(c, "for Layers Keys · by JB Praise", tx, top * 0.74f, top * 0.17f, TEXT2, false);
        p.setTypeface(bold);
        String[] tabs = {"MIXEUR", "LIVE", "RÉGLAGES"};
        for (int i = 0; i < 3; i++) {
            button(c, tabX(i), top * 0.16f, tabW(), top * 0.68f, tabs[i], st.page == i, GOLD, top * 0.24f);
        }
        boolean ok = host.connected();
        float sx = W * 0.79f, sw = W * 0.21f - dp(10);
        int col = ok ? GREEN : 0xffff6b6b;
        rf.set(sx, top * 0.2f, sx + sw, top * 0.8f);
        p.setColor(ok ? 0x5a1e5037 : 0x5a5a1e28);
        c.drawRoundRect(rf, dp(9), dp(9), p);
        stroke(c, rf, dp(9), ok ? 0xff2f6b4a : 0xff8a3040);
        p.setColor((col & 0xffffff) | 0x55000000);
        c.drawCircle(sx + top * 0.3f, top * 0.5f, top * 0.13f, p);
        p.setColor(col);
        c.drawCircle(sx + top * 0.3f, top * 0.5f, top * 0.075f, p);
        textFit(c, ok ? "CONNECTÉ" : "NON CONNECTÉ", sx + sw / 2 + top * 0.12f, top * 0.5f, top * 0.22f, sw - top * 0.6f, col);
    }

    // ---- MIXEUR

    private float stripW() { return (W - dp(10)) / 9f; }
    private float stripX(int i) { return dp(5) + i * stripW(); }
    private float btnTop() { return top + dp(36); }
    private float btnH() { return Math.max(dp(40), H * 0.10f); }
    private float fadTop() { return btnTop() + btnH() + dp(12); }
    private float fadBot() { return H - dp(34); }

    private void drawMixer(Canvas c) {
        for (int i = 0; i < 9; i++) {
            float x = stripX(i), w = stripW() - dp(6);
            boolean master = i == 8;
            int col = master ? GOLD : TRACK[i];
            float y0 = top + dp(6), h = H - top - dp(10);
            rf.set(x, y0, x + w, y0 + h);
            if (master) glow(c, rf, dp(10), GOLD);
            p.setAlpha(255);
            p.setShader(new LinearGradient(0, y0, 0, y0 + h, PANEL, PANEL2, Shader.TileMode.CLAMP));
            c.drawRoundRect(rf, dp(10), dp(10), p);
            p.setShader(null);
            stroke(c, rf, dp(10), master ? GOLD : EDGE);
            // liseré de couleur en haut (couleur de la piste)
            c.save();
            c.clipRect(x, y0, x + w, y0 + dp(3));
            p.setColor(col);
            c.drawRoundRect(rf, dp(10), dp(10), p);
            c.restore();
            if (master) {
                textFit(c, "GÉNÉRAL", x + w / 2, top + dp(18), dp(14), w - dp(8), GOLD_HI);
                p.setTypeface(semi);
                textFit(c, "VOLUME", x + w / 2, top + dp(33), dp(9), w - dp(8), TEXT2);
                p.setTypeface(bold);
            } else {
                // numéro à la couleur de la piste + nom (toucher pour renommer)
                p.setTypeface(bold);
                text(c, String.valueOf(i + 1), x + dp(8), top + dp(22), dp(20), st.mute[i] ? TEXT2 : col, false);
                p.setTypeface(semi);
                p.setTextSize(dp(20));
                float nx = x + dp(12) + p.measureText(String.valueOf(i + 1)) * 0.6f + dp(4);
                textLeftFit(c, st.names[i] + "  ✎", nx, top + dp(22), dp(11), x + w - dp(4) - nx, st.mute[i] ? TEXT2 : TEXT);
                p.setTypeface(bold);
                float bw = (w - dp(16)) / 3f;
                float by = btnTop(), bh = btnH();
                button(c, x + dp(4), by, bw, bh, "M", st.mute[i], RED, bh * 0.42f);
                button(c, x + dp(8) + bw, by, bw, bh, "S", st.solo[i], GOLD, bh * 0.42f);
                button(c, x + dp(12) + 2 * bw, by, bw, bh, "H", st.hold[i], BLUE, bh * 0.42f);
            }
            float v = master ? st.master : st.vol[i];
            drawFader(c, x + w / 2, fadTop(), fadBot(), w, v, master ? GOLD : (st.mute[i] ? 0xff5d6680 : col));
            textFit(c, Math.round(v * 100) + " %", x + w / 2, H - dp(20), dp(13), w - dp(8), master ? GOLD_HI : 0xffc9d4ea);
        }
    }

    // texte aligné à gauche, réduit pour tenir dans la largeur
    private void textLeftFit(Canvas c, String s, float x, float cy, float size, float maxW, int col) {
        p.setTextSize(size);
        float w = p.measureText(s);
        if (w > maxW && w > 0) size = Math.max(size * maxW / w, dp(7));
        text(c, s, x, cy, size, col, false);
    }

    private void drawFader(Canvas c, float cx, float y0, float y1, float w, float v, int col) {
        float gw = dp(5);
        float capH = Math.max(dp(26), (y1 - y0) * 0.08f), capW = Math.min(w * 0.62f, dp(70));
        float yy = y1 - capH / 2 - v * (y1 - y0 - capH);
        // rail sombre
        rf.set(cx - gw / 2, y0, cx + gw / 2, y1);
        p.setColor(RAIL);
        c.drawRoundRect(rf, gw / 2, gw / 2, p);
        // partie allumée à la couleur de la piste, avec halo
        float fy = yy + capH / 2;
        if (y1 - fy > 1) {
            for (int k = 3; k >= 1; k--) {
                float e = dp(1.6f) * k;
                rf.set(cx - gw / 2 - e, fy, cx + gw / 2 + e, y1);
                p.setColor((col & 0xffffff) | ((18 + (3 - k) * 12) << 24));
                c.drawRoundRect(rf, gw, gw, p);
            }
            rf.set(cx - gw / 2, fy, cx + gw / 2, y1);
            p.setColor(col);
            c.drawRoundRect(rf, gw / 2, gw / 2, p);
        }
        // bouton du fader (clair, comme dans Layers Keys)
        rf.set(cx - capW / 2, yy - capH / 2 + dp(3), cx + capW / 2, yy + capH / 2 + dp(3));
        p.setColor(0x90000000);
        c.drawRoundRect(rf, dp(6), dp(6), p);
        rf.set(cx - capW / 2, yy - capH / 2, cx + capW / 2, yy + capH / 2);
        p.setAlpha(255);
            p.setShader(new LinearGradient(0, rf.top, 0, rf.bottom, 0xffeef1f7, 0xff9aa3b4, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, dp(6), dp(6), p);
        p.setShader(null);
        p.setColor(0x55303a4c);
        c.drawRect(rf.left + dp(6), yy - dp(0.8f), rf.right - dp(6), yy + dp(0.8f), p);
    }

    // ---- LIVE

    private void drawLive(Canvas c) {
        float y0 = top + dp(12), h = H - y0 - dp(12);
        float lw = W * 0.58f;
        p.setTypeface(bold);
        p.setLetterSpacing(0.25f);
        text(c, "PRESETS", dp(14), y0 + dp(8), dp(11), GOLD, false);
        p.setLetterSpacing(0);
        float gy = y0 + dp(24), gh = h - dp(24);
        float bw = (lw - dp(14) - dp(30)) / 4f, bh = (gh - dp(10)) / 2f;
        for (int k = 0; k < 8; k++) {
            float x = dp(14) + (k % 4) * (bw + dp(10)), y = gy + (k / 4) * (bh + dp(10));
            boolean on = st.preset == k;
            rf.set(x, y, x + bw, y + bh);
            if (on) glow(c, rf, dp(10), GOLD);
            p.setAlpha(255);
            p.setShader(new LinearGradient(0, y, 0, y + bh, on ? 0xff2a2a22 : 0xff1b2741, on ? 0xff17170f : 0xff111a2d, Shader.TileMode.CLAMP));
            c.drawRoundRect(rf, dp(10), dp(10), p);
            p.setShader(null);
            p.setStrokeWidth(on ? dp(2) : dp(1));
            p.setStyle(Paint.Style.STROKE);
            p.setColor(on ? GOLD_HI : 0xff2a3a58);
            c.drawRoundRect(rf, dp(10), dp(10), p);
            p.setStyle(Paint.Style.FILL);
            p.setTypeface(semi);
            text(c, "PRESET " + (k + 1), x + dp(12), y + dp(16), Math.min(dp(11), bh * 0.12f), on ? GOLD_HI : TEXT2, false);
            p.setTypeface(bold);
            text(c, String.valueOf(k + 1), x + dp(12), y + bh - Math.min(dp(26), bh * 0.28f), Math.min(dp(40), bh * 0.42f), on ? GOLD_HI : 0xffd9e2f3, false);
        }
        float rx = lw + dp(10), rw = W - rx - dp(14);
        float rh = (h - dp(30)) / 4f;
        float ts = Math.min(rh * 0.26f, dp(16));
        button(c, rx, y0, rw, rh, st.leslieFast ? "LESLIE : RAPIDE" : "LESLIE : LENT", st.leslieFast, GOLD, ts);
        button(c, rx, y0 + rh + dp(10), rw, rh, "SUSTAIN (tenir)", st.sustain, BLUE, ts);
        // tout arrêter : toujours rouge (comme dans Layers Keys)
        float sy = y0 + 2 * (rh + dp(10));
        rf.set(rx, sy, rx + rw, sy + rh);
        if (st.panicFlash) glow(c, rf, dp(9), RED);
        p.setAlpha(255);
            p.setShader(new LinearGradient(0, sy, 0, sy + rh, st.panicFlash ? 0xff8a2a38 : 0xff5a1f29, 0xff3a141b, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, dp(9), dp(9), p);
        p.setShader(null);
        stroke(c, rf, dp(9), 0xffa5404f);
        textFit(c, "TOUT ARRÊTER", rx + rw / 2, sy + rh / 2, ts, rw - dp(8), 0xffffb1bc);
        // réverbération
        float fy = y0 + 3 * (rh + dp(10));
        rf.set(rx, fy, rx + rw, fy + rh);
        p.setAlpha(255);
            p.setShader(new LinearGradient(0, fy, 0, fy + rh, 0xff1d2a45, 0xff141d31, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, dp(9), dp(9), p);
        p.setShader(null);
        stroke(c, rf, dp(9), 0xff2a3a58);
        text(c, "RÉVERBÉRATION " + Math.round(st.reverb * 100) + " %", rx + dp(14), fy + rh * 0.3f, Math.min(rh * 0.2f, dp(13)), TEXT, false);
        float tx0 = rx + dp(20), tx1 = rx + rw - dp(20), ty = fy + rh * 0.68f;
        rf.set(tx0, ty - dp(3), tx1, ty + dp(3));
        p.setColor(RAIL);
        c.drawRoundRect(rf, dp(3), dp(3), p);
        rf.set(tx0, ty - dp(3), tx0 + (tx1 - tx0) * st.reverb, ty + dp(3));
        p.setColor(GOLD);
        c.drawRoundRect(rf, dp(3), dp(3), p);
        float kx = tx0 + (tx1 - tx0) * st.reverb;
        p.setColor(0x55f3c75a);
        c.drawCircle(kx, ty, dp(15), p);
        p.setColor(GOLD_HI);
        c.drawCircle(kx, ty, dp(10), p);
    }

    // ---- RÉGLAGES

    private float setRowH() { return Math.max(dp(46), (H - top) / 7.5f); }

    private void drawSettings(Canvas c) {
        float x = dp(18), y = top + dp(12), rh = setRowH(), w = W - 2 * x;
        float ts = Math.min(rh * 0.32f, dp(16));
        // USB
        box(c, x, y, w, rh * 1.6f, dp(10), PANEL2, EDGE);
        text(c, "CÂBLE USB (le plus rapide)", x + dp(14), y + rh * 0.35f, ts, GOLD, false);
        text(c, host.usbStatus(), x + dp(14), y + rh * 0.8f, ts, TEXT, false);
        text(c, "Branche le câble, puis dans la notification « USB » du téléphone choisis « MIDI ».", x + dp(14), y + rh * 1.25f, ts * 0.85f, TEXT2, false);
        button(c, x + w - dp(150), y + rh * 0.3f, dp(136), rh * 0.75f, "ACTUALISER", false, GOLD, ts * 0.9f);
        y += rh * 1.6f + dp(10);
        // Wi-Fi
        box(c, x, y, w, rh * 2.1f, dp(10), PANEL, EDGE);
        text(c, "WI-FI (réseau MIDI Apple / rtpMIDI)", x + dp(14), y + rh * 0.35f, ts, GOLD, false);
        text(c, host.wifiStatus(), x + dp(14), y + rh * 0.8f, ts, TEXT, false);
        text(c, "Mac : Configuration audio et MIDI > Fenêtre > Afficher le studio MIDI > Réseau > « Layers Remote » > Se connecter.", x + dp(14), y + rh * 1.25f, ts * 0.8f, TEXT2, false);
        text(c, "Windows : installe « rtpMIDI » (gratuit), puis connecte « Layers Remote » dans sa liste.", x + dp(14), y + rh * 1.65f, ts * 0.8f, TEXT2, false);
        y += rh * 2.1f + dp(10);
        // canal MIDI + boutons + renvoyer
        float cw = (w - dp(20)) / 3f;
        box(c, x, y, cw, rh, dp(10), PANEL, EDGE);
        text(c, "CANAL MIDI : " + (st.channel + 1), x + cw / 2, y + rh / 2, ts, TEXT, true);
        button(c, x + dp(6), y + rh * 0.15f, rh * 0.7f, rh * 0.7f, "−", false, GOLD, ts * 1.3f);
        button(c, x + cw - dp(6) - rh * 0.7f, y + rh * 0.15f, rh * 0.7f, rh * 0.7f, "+", false, GOLD, ts * 1.3f);
        button(c, x + cw + dp(10), y, cw, rh, st.momentary ? "BOUTONS : MOMENTANÉS" : "BOUTONS : BASCULE", !st.momentary, BLUE, ts * 0.9f);
        button(c, x + 2 * (cw + dp(10)), y, cw, rh, "RENVOYER TOUT", false, GOLD, ts * 0.9f);
        y += rh + dp(10);
        text(c, "Momentané (conseillé) : chaque appui fait basculer Muet / Solo / Hold dans Layers Keys et les DAW.", x, y + dp(10), ts * 0.8f, TEXT2, false);
        text(c, "Layers Keys : Paramètres > « Associer la télécommande Layers Remote ». DAW : MIDI Learn sur chaque bouton.", x, y + dp(32), ts * 0.8f, TEXT2, false);
        text(c, "Touche le nom d'une piste (page MIXEUR) pour la renommer.", x, y + dp(54), ts * 0.8f, TEXT2, false);
    }

    // ---------------------------------------------------------------- toucher

    private static boolean in(float x, float y, float rx, float ry, float rw, float rh) {
        return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
    }

    @Override public boolean onTouchEvent(MotionEvent e) {
        int a = e.getActionMasked();
        int i = e.getActionIndex();
        switch (a) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                down(e.getPointerId(i), e.getX(i), e.getY(i));
                break;
            case MotionEvent.ACTION_MOVE:
                for (int k = 0; k < e.getPointerCount(); k++) move(e.getPointerId(k), e.getY(k), e.getX(k));
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                up(e.getPointerId(i));
                break;
            case MotionEvent.ACTION_CANCEL:
                for (int k = 0; k < MAXP; k++) up(k);
                break;
        }
        invalidate();
        return true;
    }

    private void tick() { performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY); }

    private void down(int id, float x, float y) {
        if (id < 0 || id >= MAXP) return;
        holdKind[id] = H_NONE;
        // onglets
        if (y < top) {
            for (int t = 0; t < 3; t++) {
                if (in(x, y, tabX(t), 0, tabW(), top)) { st.page = t; tick(); st.changed = true; }
            }
            return;
        }
        if (st.page == PAGE_MIX) {
            for (int s = 0; s < 9; s++) {
                float sx = stripX(s), w = stripW() - dp(6);
                if (x < sx || x > sx + w) continue;
                if (y < btnTop() - dp(4) && s < 8) { host.rename(s); return; }
                if (s < 8 && y >= btnTop() && y <= btnTop() + btnH()) {
                    float bw = (w - dp(16)) / 3f;
                    int b = (int) ((x - sx - dp(4)) / (bw + dp(4)));
                    b = Math.max(0, Math.min(2, b));
                    holdKind[id] = H_BTN;
                    holdIdx[id] = s * 3 + b;
                    st.pressTrackButton(s, b, true);
                    tick();
                    return;
                }
                if (y >= fadTop() - dp(10)) {
                    holdKind[id] = H_FADER;
                    holdIdx[id] = s;
                    holdY[id] = y;
                    holdV[id] = s == 8 ? st.master : st.vol[s];
                }
                return;
            }
        } else if (st.page == PAGE_LIVE) {
            float y0 = top + dp(12), h = H - y0 - dp(12), lw = W * 0.58f;
            float gy = y0 + dp(24), gh = h - dp(24);
            float bw = (lw - dp(14) - dp(30)) / 4f, bh = (gh - dp(10)) / 2f;
            for (int k = 0; k < 8; k++) {
                float bx = dp(14) + (k % 4) * (bw + dp(10)), by = gy + (k / 4) * (bh + dp(10));
                if (in(x, y, bx, by, bw, bh)) { st.choosePreset(k); tick(); return; }
            }
            float rx = lw + dp(10), rw = W - rx - dp(14), rh = (h - dp(30)) / 4f;
            if (in(x, y, rx, y0, rw, rh)) { st.toggleLeslie(); tick(); return; }
            if (in(x, y, rx, y0 + rh + dp(10), rw, rh)) {
                holdKind[id] = H_BTN; holdIdx[id] = -1; st.setSustain(true); tick(); return;
            }
            if (in(x, y, rx, y0 + 2 * (rh + dp(10)), rw, rh)) {
                holdKind[id] = H_BTN; holdIdx[id] = -2; st.panic(); tick(); return;
            }
            float fy = y0 + 3 * (rh + dp(10));
            if (in(x, y, rx, fy, rw, rh)) {
                holdKind[id] = H_HFADER; holdY[id] = x; holdV[id] = st.reverb;
            }
        } else {
            float sx = dp(18), sy = top + dp(12), rh = setRowH(), w = W - 2 * sx;
            if (in(x, y, sx + w - dp(150), sy + rh * 0.3f, dp(136), rh * 0.75f)) { host.rescanUsb(); tick(); return; }
            float cy = sy + rh * 1.6f + dp(10) + rh * 2.1f + dp(10);
            float cw = (w - dp(20)) / 3f;
            if (y >= cy && y <= cy + rh) {
                if (x >= sx && x <= sx + cw / 2) { st.channel = (st.channel + 15) % 16; st.changed = true; tick(); }
                else if (x > sx + cw / 2 && x <= sx + cw) { st.channel = (st.channel + 1) % 16; st.changed = true; tick(); }
                else if (x >= sx + cw + dp(10) && x <= sx + 2 * cw + dp(10)) { st.momentary = !st.momentary; st.changed = true; tick(); }
                else if (x >= sx + 2 * (cw + dp(10))) { st.sendAll(); tick(); }
            }
        }
    }

    private void move(int id, float y, float x) {
        if (id < 0 || id >= MAXP) return;
        if (holdKind[id] == H_FADER) {
            float span = fadBot() - fadTop();
            float v = holdV[id] + (holdY[id] - y) / span;
            v = Math.max(0, Math.min(1, v));
            st.setFader(holdIdx[id], v);
        } else if (holdKind[id] == H_HFADER) {
            float span = W * 0.35f;
            float v = holdV[id] + (x - holdY[id]) / span;
            st.setReverb(Math.max(0, Math.min(1, v)));
        }
    }

    private void up(int id) {
        if (id < 0 || id >= MAXP) return;
        if (holdKind[id] == H_BTN) {
            int k = holdIdx[id];
            if (k >= 0) st.pressTrackButton(k / 3, k % 3, false);
            else if (k == -1) st.setSustain(false);
            else if (k == -2) st.panicFlash = false;
        }
        holdKind[id] = H_NONE;
    }
}
