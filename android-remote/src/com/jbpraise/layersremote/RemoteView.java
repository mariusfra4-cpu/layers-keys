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
 *   - en haut, comme Layers Keys 1.0.1 : logo, 8 presets, TOUT ARRÊTER, connexion ;
 *   - au centre : 8 pistes (nom, M / S / H, fader de volume) + fader du volume général ;
 *   - à droite, panneau LIVE : sustain, réverbération, réglages (le Leslie est automatique dans Layers Keys) ;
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

    static final int PAGE_MIX = 0, PAGE_SET = 2; // un seul écran de jeu (mixeur + LIVE) et les réglages

    // couleurs : les mêmes que Layers Keys (ui_draw.go : trackCols, or, fond bleu nuit)
    // couleurs exactes de Layers Keys 1.0.1 (ui_draw.go : colGold, colRed, colBlue, boutons, fiches de presets, pistes)
    static final int BG = 0xff05080e, BG2 = 0xff0a101b, PANEL = 0xff16203a, PANEL2 = 0xff0d1424, EDGE = 0xff26364f,
        GOLD = 0xfff2b705, GOLD_HI = 0xffffd23a, GOLD_DIM = 0xff8a6a08, TEXT = 0xffeaeef6, TEXT2 = 0xff8d9ab2,
        RED = 0xffe03a3a, BLUE = 0xff38a1ff, GREEN = 0xff3ddc84, DARK = 0xff16110a, RAIL = 0xff070b12,
        BTN_TOP = 0xff2b3850, BTN_BOT = 0xff172134, BTN_EDGE = 0xff3a4c6b,
        PRE_TOP = 0xff1a2538, PRE_BOT = 0xff0f1625, PRE_EDGE = 0xff2b3b57;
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
        top = Math.max(H * 0.13f, dp(56));
        p.setShader(new android.graphics.RadialGradient(W / 2, 0, Math.max(W, H) * 0.9f, BG2, BG, Shader.TileMode.CLAMP));
        c.drawRect(0, 0, W, H, p);
        p.setShader(null);
        drawTop(c);
        if (st.page == PAGE_SET) drawSettings(c); else drawMixer(c);
        drawPanel(c);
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

    // bouton comme dans Layers Keys : dégradé bleu nuit, liseré clair en haut ; allumé = couleur pleine avec halo
    private void button(Canvas c, float x, float y, float w, float h, String label, boolean on, int onCol, float ts) {
        rf.set(x, y, x + w, y + h);
        float r = Math.min(dp(7), h * 0.3f);
        p.setStyle(Paint.Style.FILL);
        int t = BTN_TOP, b = BTN_BOT, e = BTN_EDGE;
        if (on) {
            glow(c, rf, r, onCol);
            t = mix(onCol, 0xffffffff, 0.25f); b = onCol; e = mix(onCol, 0xffffffff, 0.45f);
        }
        p.setAlpha(255);
        p.setShader(new LinearGradient(0, y, 0, y + h, t, b, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, r, r, p);
        p.setShader(null);
        stroke(c, rf, r, e);
        p.setColor(0x21ffffff);
        c.drawRect(x + dp(4), y + dp(1), x + w - dp(4), y + dp(2), p);
        int tc = on ? (onCol == RED ? 0xffffffff : DARK) : TEXT;
        textFit(c, label, x + w / 2, y + h / 2, ts, w - dp(8), tc);
    }

    static int mix(int a, int b, float f) {
        int r = (int) (((a >> 16) & 255) * (1 - f) + ((b >> 16) & 255) * f);
        int g = (int) (((a >> 8) & 255) * (1 - f) + ((b >> 8) & 255) * f);
        int bl = (int) ((a & 255) * (1 - f) + (b & 255) * f);
        return 0xff000000 | (r << 16) | (g << 8) | bl;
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

    // ---- barre du haut (comme Layers Keys 1.0.1 : logo, 8 presets, TOUT ARRÊTER, connexion)

    float presetX(int k) { return W * 0.155f + k * (presetW() + dp(5)); }
    float presetW() { return (W * 0.595f - 7 * dp(5)) / 8f; }
    float stopX() { return W * 0.758f; }
    float stopW() { return W * 0.112f; }
    float connX() { return W * 0.878f; }
    float connW() { return W - dp(8) - connX(); }
    float barY() { return top * 0.14f; }
    float barH() { return top * 0.72f; }

    private void drawTop(Canvas c) {
        p.setColor(0x33f2b705);
        c.drawRect(0, top - dp(1), W, top, p);
        float ls = top * 0.56f, lx = dp(10), ly = (top - ls) / 2;
        if (logo != null) {
            rf.set(lx, ly, lx + ls, ly + ls);
            c.drawBitmap(logo, null, rf, p);
        }
        float tx = lx + (logo != null ? ls + dp(7) : 0), tw = W * 0.15f - tx - dp(4);
        p.setTypeface(bold);
        textLeftFit(c, "Layers Remote", tx, top * 0.42f, top * 0.27f, tw, GOLD_HI);
        p.setTypeface(semi);
        textLeftFit(c, "for Layers Keys · by JB Praise", tx, top * 0.72f, top * 0.14f, tw, TEXT2);
        p.setTypeface(bold);
        for (int k = 0; k < 8; k++) drawPreset(c, k);
        // TOUT ARRÊTER (bleu nuit, rouge à l'appui, comme dans Layers Keys)
        float x = stopX(), y = barY(), w = stopW(), h = barH();
        rf.set(x, y, x + w, y + h);
        if (st.panicFlash) glow(c, rf, dp(8), RED);
        p.setAlpha(255);
        p.setShader(new LinearGradient(0, y, 0, y + h, st.panicFlash ? 0xff5a1a22 : PRE_TOP, st.panicFlash ? 0xff3a1018 : PRE_BOT, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, dp(8), dp(8), p);
        p.setShader(null);
        stroke(c, rf, dp(8), st.panicFlash ? RED : PRE_EDGE);
        textFit(c, "TOUT ARRÊTER", x + w / 2, y + h * 0.38f, h * 0.27f, w - dp(10), TEXT);
        p.setTypeface(semi);
        textFit(c, "notes bloquées", x + w / 2, y + h * 0.72f, h * 0.17f, w - dp(10), TEXT2);
        p.setTypeface(bold);
        // connexion
        boolean ok = host.connected();
        float sx = connX(), sw = connW();
        int col = ok ? GREEN : RED;
        rf.set(sx, y, sx + sw, y + h);
        p.setColor(ok ? 0xff0f2a1f : 0xff2a1418);
        c.drawRoundRect(rf, dp(8), dp(8), p);
        stroke(c, rf, dp(8), ok ? 0xff2f6b4a : 0xff8a3040);
        p.setColor((col & 0xffffff) | 0x55000000);
        c.drawCircle(sx + h * 0.26f, y + h / 2, h * 0.13f, p);
        p.setColor(col);
        c.drawCircle(sx + h * 0.26f, y + h / 2, h * 0.08f, p);
        float t0 = sx + h * 0.46f;
        textFit(c, ok ? "CONNECTÉ" : "NON CONNECTÉ", (t0 + sx + sw - dp(4)) / 2, y + h / 2, h * 0.22f, sx + sw - dp(6) - t0, col);
    }

    // fiche de preset : bleu nuit, coin replié ; le preset choisi est doré (cadre, halo, numéro)
    private void drawPreset(Canvas c, int k) {
        float x = presetX(k), y = barY(), w = presetW(), h = barH(), r = dp(8);
        boolean on = st.preset == k;
        rf.set(x, y, x + w, y + h);
        if (on) glow(c, rf, r, GOLD);
        p.setAlpha(255);
        p.setShader(new LinearGradient(0, y, 0, y + h, on ? 0xff3a3a2a : PRE_TOP, on ? 0xff1a1d1a : PRE_BOT, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, r, r, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(on ? dp(2) : dp(1));
        p.setColor(on ? GOLD_HI : PRE_EDGE);
        c.drawRoundRect(rf, r, r, p);
        p.setStyle(Paint.Style.FILL);
        // coin replié
        float f = Math.min(w, h) * 0.22f;
        android.graphics.Path tri = new android.graphics.Path();
        tri.moveTo(x + w - f - r * 0.3f, y);
        tri.lineTo(x + w - r * 0.3f, y);
        tri.lineTo(x + w, y + r * 0.3f);
        tri.lineTo(x + w, y + f + r * 0.3f);
        tri.close();
        p.setColor(on ? GOLD_HI : PRE_EDGE);
        c.drawPath(tri, p);
        p.setTypeface(semi);
        p.setLetterSpacing(0.22f);
        textLeftFit(c, "PRESET", x + dp(8), y + h * 0.28f, h * 0.15f, w - f - dp(10), on ? GOLD_HI : TEXT2);
        p.setLetterSpacing(0);
        p.setTypeface(bold);
        text(c, String.valueOf(k + 1), x + dp(8), y + h * 0.66f, h * 0.38f, on ? GOLD_HI : TEXT, false);
    }

    // ---- MIXEUR

    private float stripW() { return (panelX() - dp(8) - dp(5)) / 9f; }
    float panelX() { return W - dp(8) - panelW(); }
    float panelW() { return W * 0.19f; }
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

    // ---- panneau LIVE (à droite) : sustain, réverbération, réglages. Le Leslie est automatique dans Layers Keys.

    float pY0() { return top + dp(6); }
    float pLiveY() { return pY0() + dp(30); }
    float pLiveH() { return (H - top) * 0.26f; }
    float pRevY() { return pLiveY() + pLiveH() + dp(14); }
    float pSetH() { return Math.max(dp(38), (H - top) * 0.13f); }
    float pSetY() { return H - dp(10) - dp(10) - pSetH(); }

    private void drawPanel(Canvas c) {
        float x = panelX(), y0 = pY0(), w = panelW(), h = H - dp(4) - y0;
        rf.set(x, y0, x + w, y0 + h);
        p.setAlpha(255);
        p.setShader(new LinearGradient(0, y0, 0, y0 + h, PANEL, PANEL2, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, dp(9), dp(9), p);
        p.setShader(null);
        stroke(c, rf, dp(9), EDGE);
        float ix = x + dp(10), iw = w - dp(20);
        p.setTypeface(bold);
        p.setLetterSpacing(0.3f);
        text(c, "LIVE", ix, y0 + dp(15), dp(10), GOLD, false);
        p.setLetterSpacing(0);
        float ts = Math.min(pLiveH() * 0.2f, dp(15));
        button(c, ix, pLiveY(), iw, pLiveH(), "SUSTAIN (tenir)", st.sustain, BLUE, ts);
        // réverbération
        float ry = pRevY();
        p.setTypeface(semi);
        textLeftFit(c, "Réverbération", ix, ry + dp(8), dp(13), iw * 0.6f, TEXT);
        p.setTypeface(bold);
        p.setTextSize(dp(12));
        p.setColor(GOLD_HI);
        p.setTextAlign(Paint.Align.RIGHT);
        Paint.FontMetrics fm = p.getFontMetrics();
        c.drawText(Math.round(st.reverb * 100) + " %", ix + iw, ry + dp(8) - (fm.ascent + fm.descent) / 2, p);
        p.setTextAlign(Paint.Align.LEFT);
        float tx0 = ix + dp(8), tx1 = ix + iw - dp(8), ty = ry + dp(34);
        rf.set(tx0, ty - dp(3), tx1, ty + dp(3));
        p.setColor(RAIL);
        c.drawRoundRect(rf, dp(3), dp(3), p);
        float kx = tx0 + (tx1 - tx0) * st.reverb;
        rf.set(tx0, ty - dp(3), kx, ty + dp(3));
        p.setColor(GOLD);
        c.drawRoundRect(rf, dp(3), dp(3), p);
        rf.set(kx - dp(8), ty - dp(12), kx + dp(8), ty + dp(12));
        p.setShader(new LinearGradient(0, rf.top, 0, rf.bottom, 0xffeef1f7, 0xff9aa3b4, Shader.TileMode.CLAMP));
        c.drawRoundRect(rf, dp(4), dp(4), p);
        p.setShader(null);
        stroke(c, rf, dp(4), GOLD);
        button(c, ix, pSetY(), iw, pSetH(), st.page == PAGE_SET ? "◀  MIXEUR" : "RÉGLAGES", st.page == PAGE_SET, GOLD, Math.min(pSetH() * 0.34f, dp(14)));
    }

    // ---- RÉGLAGES

    private float setRowH() { return Math.max(dp(30), (H - top - dp(16)) / 7.4f); }

    private void drawSettings(Canvas c) {
        float x = dp(10), y = top + dp(8), rh = setRowH(), w = panelX() - dp(10) - x;
        float ts = Math.min(rh * 0.32f, dp(16));
        // USB
        box(c, x, y, w, rh * 1.6f, dp(10), PANEL2, EDGE);
        textLeftFit(c, "CÂBLE USB (le plus rapide)", x + dp(14), y + rh * 0.35f, ts, w - dp(28), GOLD);
        textLeftFit(c, host.usbStatus(), x + dp(14), y + rh * 0.8f, ts, w - dp(28), TEXT);
        textLeftFit(c, "Branche le câble, puis dans la notification « USB » du téléphone choisis « MIDI ».", x + dp(14), y + rh * 1.25f, ts * 0.85f, w - dp(28), TEXT2);
        button(c, x + w - dp(150), y + rh * 0.3f, dp(136), rh * 0.75f, "ACTUALISER", false, GOLD, ts * 0.9f);
        y += rh * 1.6f + dp(10);
        // Wi-Fi
        box(c, x, y, w, rh * 2.1f, dp(10), PANEL, EDGE);
        textLeftFit(c, "WI-FI (réseau MIDI Apple / rtpMIDI)", x + dp(14), y + rh * 0.35f, ts, w - dp(28), GOLD);
        textLeftFit(c, host.wifiStatus(), x + dp(14), y + rh * 0.8f, ts, w - dp(28), TEXT);
        textLeftFit(c, "Mac : Configuration audio et MIDI > Studio MIDI > Réseau > « Layers Remote » > Se connecter.", x + dp(14), y + rh * 1.25f, ts * 0.8f, w - dp(28), TEXT2);
        textLeftFit(c, "Windows : installe « rtpMIDI » (gratuit), puis connecte « Layers Remote » dans sa liste.", x + dp(14), y + rh * 1.65f, ts * 0.8f, w - dp(28), TEXT2);
        y += rh * 2.1f + dp(10);
        // canal MIDI + boutons + renvoyer
        float cw = (w - dp(20)) / 3f;
        box(c, x, y, cw, rh, dp(10), PANEL, EDGE);
        textFit(c, "CANAL MIDI : " + (st.channel + 1), x + cw / 2, y + rh / 2, ts, cw - 2 * (rh * 0.7f + dp(6)) - dp(6), TEXT);
        button(c, x + dp(6), y + rh * 0.15f, rh * 0.7f, rh * 0.7f, "−", false, GOLD, ts * 1.3f);
        button(c, x + cw - dp(6) - rh * 0.7f, y + rh * 0.15f, rh * 0.7f, rh * 0.7f, "+", false, GOLD, ts * 1.3f);
        button(c, x + cw + dp(10), y, cw, rh, st.momentary ? "BOUTONS : MOMENTANÉS" : "BOUTONS : BASCULE", !st.momentary, BLUE, ts * 0.9f);
        button(c, x + 2 * (cw + dp(10)), y, cw, rh, "RENVOYER TOUT", false, GOLD, ts * 0.9f);
        y += rh + dp(4);
        textLeftFit(c, "Momentané (conseillé) : chaque appui fait basculer Muet / Solo / Hold dans Layers Keys et les DAW.", x, y + rh * 0.25f, ts * 0.8f, w - dp(28), TEXT2);
        textLeftFit(c, "Layers Keys : Paramètres > « Associer la télécommande Layers Remote ». DAW : MIDI Learn sur chaque bouton.", x, y + rh * 0.6f, ts * 0.8f, w - dp(28), TEXT2);
        textLeftFit(c, "Touche le nom d'une piste (écran principal) pour la renommer.", x, y + rh * 0.95f, ts * 0.8f, w - dp(28), TEXT2);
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
        // barre du haut : presets, tout arrêter
        if (y < top) {
            for (int k = 0; k < 8; k++) {
                if (in(x, y, presetX(k), 0, presetW(), top)) { st.choosePreset(k); tick(); return; }
            }
            if (in(x, y, stopX(), 0, stopW(), top)) { holdKind[id] = H_BTN; holdIdx[id] = -2; st.panic(); tick(); }
            return;
        }
        // panneau LIVE
        if (x >= panelX()) {
            float ix = panelX() + dp(10), iw = panelW() - dp(20);
            if (in(x, y, ix - dp(6), pLiveY(), iw + dp(12), pLiveH())) {
                holdKind[id] = H_BTN; holdIdx[id] = -1; st.setSustain(true); tick(); return;
            }
            if (y >= pRevY() && y <= pRevY() + dp(52)) {
                holdKind[id] = H_HFADER; holdY[id] = x; holdV[id] = st.reverb; return;
            }
            if (y >= pSetY() - dp(4)) {
                st.page = st.page == PAGE_SET ? PAGE_MIX : PAGE_SET; st.changed = true; tick();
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
        } else {
            float sx = dp(10), sy = top + dp(8), rh = setRowH(), w = panelX() - dp(10) - sx;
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
            float span = panelW() * 0.85f;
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
