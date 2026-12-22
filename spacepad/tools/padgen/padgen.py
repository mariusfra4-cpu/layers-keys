#!/usr/bin/env python3
# Spacepad : generateur de pads originaux (sons crees de zero, aucun echantillon).
# Chaque son est construit dans le domaine frequentiel avec une periode exacte de P secondes :
# le son est donc parfaitement periodique. On rend P + X secondes (les X dernieres = les X premieres),
# ce qui donne une boucle sans aucune jointure audible dans Spacepad (fondu de X s sur un contenu identique).
import argparse, os, subprocess, sys
import numpy as np

SR = 44100
NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

# style : (voix, couleur)
#   voicing : liste (demi-tons au-dessus de la fondamentale, gain dB) ; 'T' = tierce (majeure ou mineure)
#   fc      : frequence de coupure du filtre (Hz) ; slope : pente
#   bw0/bwk : largeur de chaque partiel (Hz) = bw0 + bwk * f  -> mouvement, respiration
#   shimmer : niveau dB de la couche octave haute ; air : niveau dB du souffle aigu
#   evolve  : fondu lent (periode P) entre une version sombre et une version claire
STYLES = {
    "Shekinah Glory": dict(
        voicing=[(0, -3), (12, 0), (19, -2), (24, -4), ("T+24", -7), (31, -8), (26, -10), (36, -11)],
        fc=2600, slope=3, bw0=0.25, bwk=0.0035, shimmer=-9, air=-38, evolve=0.6, sub=-12),
    "Presence of God": dict(
        voicing=[(0, -1), (12, 0), (19, -3), (24, -6), ("T+24", -9), (26, -14)],
        fc=1100, slope=4, bw0=0.18, bwk=0.0020, shimmer=-24, air=-48, evolve=0.4, sub=-6),
    "Holy of Holies": dict(
        voicing=[(-12, -6), (0, 0), (7, -4), (12, -2), (19, -6), ("T+24", -14), (24, -10)],
        fc=750, slope=4, bw0=0.12, bwk=0.0015, shimmer=-30, air=-50, evolve=0.3, sub=-4),
    "Ruach": dict(
        voicing=[(12, -2), (19, -2), (24, -3), ("T+24", -8), (26, -9), (31, -8), (36, -10), (43, -14)],
        fc=4200, slope=2, bw0=0.45, bwk=0.0060, shimmer=-12, air=-30, evolve=0.8, sub=-30),
    "Living Water": dict(
        voicing=[(0, -4), (12, 0), (16 if True else 0, -60), (19, -2), ("T+24", -6), (24, -5), (31, -9), (38, -12)],
        fc=1800, slope=3, bw0=0.35, bwk=0.0045, shimmer=-14, air=-40, evolve=0.7, sub=-14),
    "In Your Presence": dict(
        voicing=[(0, -2), (7, -6), (12, 0), (19, -3), ("T+12", -12), ("T+24", -8), (24, -6), (26, -12)],
        fc=1500, slope=3, bw0=0.22, bwk=0.0028, shimmer=-18, air=-44, evolve=0.5, sub=-9),
    # pads tres doux et continus : peu d'harmoniques, aucun souffle, mouvement tres lent
    "Still Waters": dict(
        voicing=[(0, -2), (12, 0), (19, -4), (24, -8), ("T+24", -12)],
        fc=650, slope=5, bw0=0.08, bwk=0.0010, shimmer=-40, air=-70, evolve=0.2, sub=-6),
    "Gentle Whisper": dict(
        voicing=[(12, -1), (19, -3), (24, -4), ("T+24", -9), (31, -14)],
        fc=900, slope=5, bw0=0.10, bwk=0.0012, shimmer=-34, air=-60, evolve=0.25, sub=-18),
    "Selah": dict(
        voicing=[(0, -3), (7, -8), (12, 0), (19, -4), ("T+12", -14), (24, -9)],
        fc=550, slope=6, bw0=0.06, bwk=0.0008, shimmer=-45, air=-70, evolve=0.15, sub=-5),
    "Abide": dict(
        voicing=[(0, -2), (12, 0), (19, -3), ("T+24", -10), (24, -7), (26, -16)],
        fc=800, slope=5, bw0=0.12, bwk=0.0015, shimmer=-36, air=-62, evolve=0.3, sub=-8),
    # pad doux + voix de bebes heureux tres legeres en dessous
    "Cradle of Grace": dict(
        voicing=[(0, -2), (12, 0), (19, -4), (24, -7), ("T+24", -11)],
        fc=750, slope=5, bw0=0.10, bwk=0.0012, shimmer=-36, air=-62, evolve=0.25, sub=-7, babies=-22),
}
# noms uniques dans la librairie : les deux premiers styles sont aussi livres sous ces noms
STYLES["Hosanna"] = STYLES["Presence of God"]
STYLES["Eden"] = STYLES["In Your Presence"]
# bebes heureux encore plus doux, plus lointains, sur un pad tres doux
STYLES["Little Angels"] = dict(STYLES["Gentle Whisper"], babies=-26, sub=-10)


def coo(rng, f0, dur, kind):
    """une petite voix de bebe (synthese : source harmonique + formants d'un conduit vocal court)"""
    n = int(dur * SR)
    t = np.arange(n) / SR
    u = t / dur
    if kind == "giggle":       # "ah-ha-ha" : petites impulsions a ~6 Hz
        env = np.sin(np.pi * u) ** 1.5 * (0.35 + 0.65 * np.sin(np.pi * ((t * rng.uniform(5.5, 7.0)) % 1.0)) ** 2)
        pitch = f0 * (1.25 - 0.3 * u)
    else:                      # "ouuh / aah" : glissando doux qui monte puis redescend
        env = np.sin(np.pi * u) ** 2
        pitch = f0 * (1 + 0.28 * np.sin(np.pi * u ** 0.8) - 0.12 * u)
    pitch = pitch * (1 + 0.012 * np.sin(2 * np.pi * 5.5 * t))
    phase = 2 * np.pi * np.cumsum(pitch) / SR
    # voyelle qui glisse : ou (F1 550, F2 1300) -> a (F1 1100, F2 1900)
    v0, v1 = (0.0, 1.0) if rng.random() < 0.6 else (1.0, 0.3)
    v = v0 + (v1 - v0) * u
    F1, F2, F3 = 550 + 550 * v, 1300 + 600 * v, 3300
    out = np.zeros(n)
    for h in range(1, 14):
        fh = h * pitch
        a = h ** -1.4 * (np.exp(-0.5 * ((fh - F1) / 180) ** 2) + 0.6 * np.exp(-0.5 * ((fh - F2) / 250) ** 2)
                         + 0.15 * np.exp(-0.5 * ((fh - F3) / 400) ** 2) + 0.02)
        a[fh > 9000] = 0
        out += a * np.sin(h * phase)
    breath = np.convolve(rng.standard_normal(n), np.ones(6) / 6, "same") * 0.04
    return (out + breath) * env


def babies_layer(rng, root, minor, P, level_db):
    n = int(P * SR)
    third = 3 if minor else 4
    tones = [root + 36 + s for s in (0, third, 7, 12)]     # voix accordees librement sur l'accord
    dry = np.zeros((2, n))
    t = rng.uniform(0.5, 2.5)
    while t < P - 0.1:
        kind = "giggle" if rng.random() < 0.3 else "coo"
        dur = rng.uniform(0.5, 1.0) if kind == "giggle" else rng.uniform(0.45, 1.1)
        f0 = midi_hz(tones[rng.integers(len(tones))]) * rng.uniform(0.98, 1.02)
        while f0 > 520: f0 /= 2
        while f0 < 300: f0 *= 2
        c = coo(rng, f0, dur, kind) * rng.uniform(0.5, 1.0)
        pan = rng.uniform(0.2, 0.8)
        idx = (int(t * SR) + np.arange(len(c))) % n          # periodique : on replie sur la periode
        dry[0, idx] += c * np.sqrt(1 - pan)
        dry[1, idx] += c * np.sqrt(pan)
        t += dur + rng.uniform(1.2, 3.5)
    # salle douce et lointaine : reverbe circulaire (garde la periode exacte)
    ir_t = np.arange(int(3.0 * SR)) / SR
    wet = np.zeros_like(dry)
    for ch in range(2):
        ir = np.zeros(n)
        ir[:len(ir_t)] = rng.standard_normal(len(ir_t)) * np.exp(-ir_t / 0.55)
        wet[ch] = np.fft.irfft(np.fft.rfft(dry[ch]) * np.fft.rfft(ir) * (np.fft.rfftfreq(n, 1 / SR) < 5000), n)
    mix = 0.25 * dry / max(np.sqrt(np.mean(dry ** 2)), 1e-9) + wet / max(np.sqrt(np.mean(wet ** 2)), 1e-9)
    mix /= np.sqrt(np.mean(mix ** 2))
    return mix * 10 ** ((-18 + level_db) / 20)


def midi_hz(m):
    return 440.0 * 2 ** ((m - 69) / 12.0)


def add_partial(pw, f, amp, bw, P):
    """ajoute un partiel (bande etroite gaussienne) au spectre de puissance pw (bins de 1/P Hz)"""
    if f <= 20 or f >= SR / 2 - 200 or amp <= 0:
        return
    k0 = f * P
    half = max(2, int(np.ceil(3 * bw * P)))
    lo, hi = max(1, int(k0) - half), min(len(pw) - 1, int(k0) + half + 1)
    k = np.arange(lo, hi)
    w = np.exp(-0.5 * ((k / P - f) / bw) ** 2)
    s = w.sum()
    if s <= 0:
        return
    pw[lo:hi] += (amp * amp) * w / s


def build_spectrum(root, minor, st, P, bright):
    n = int(P * SR)
    pw = np.zeros(n // 2 + 1)
    third = 3 if minor else 4
    fc = min(st["fc"], 1400) * (1.0 + 0.5 * bright)
    for semis, gdb in st["voicing"]:
        if isinstance(semis, str):   # "T+24"
            semis = third + int(semis.split("+")[1])
        f0 = midi_hz(root + semis)
        g = 10 ** (gdb / 20)
        h = 1
        while h * f0 < 14000:
            f = h * f0
            # harmoniques qui baissent vite + filtre doux global vers 4,5 kHz : jamais agressif
            a = g / h ** 1.25 / np.sqrt(1 + (f / fc) ** (2 * st["slope"])) / np.sqrt(1 + (f / 4500) ** 4)
            bw = st["bw0"] + st["bwk"] * f
            add_partial(pw, f, a, bw, P)
            h += 1
    # couche shimmer : octaves hautes, larges et douces
    sh = 10 ** (min(st["shimmer"], -24) / 20) * (0.6 + 0.6 * bright)
    for semis in (24, 31, 36, 40 - (1 if minor else 0), 43):
        f = midi_hz(root + semis)
        for h in (1, 2):
            add_partial(pw, f * h, sh / h / np.sqrt(1 + (f * h / 5000) ** 4), 1.5 + 0.01 * f, P)
    # sub : fondu doux de la fondamentale grave
    add_partial(pw, midi_hz(root), 10 ** (st["sub"] / 20), 0.08, P)
    # souffle : bruit tres doux dans les aigus
    freqs = np.arange(len(pw)) / P
    air = 10 ** (min(st["air"], -58) / 20)
    band = np.exp(-0.5 * (np.log2(np.maximum(freqs, 1) / 6500) / 0.9) ** 2)
    pw += (air ** 2) * band / max(band.sum(), 1) * 40
    return pw


def render(root, minor, st, P, X, seed):
    rng = np.random.default_rng(seed)
    n = int(P * SR)
    freqs = np.arange(n // 2 + 1) / P
    out = np.zeros((2, n))
    t = np.arange(n) / n
    layers = [(0.0, np.cos(np.pi * t) ** 2), (1.0, np.sin(np.pi * t) ** 2)] if st["evolve"] > 0 else [(0.0, np.ones(n))]
    for bright, env in layers:
        mag = np.sqrt(build_spectrum(root, minor, st, P, bright * st["evolve"]))
        ph1 = rng.uniform(0, 2 * np.pi, len(mag))
        ph2 = rng.uniform(0, 2 * np.pi, len(mag))
        width = np.clip((freqs - 120) / 400, 0, 1) * 0.85      # grave au centre, aigus larges
        L = np.fft.irfft(mag * np.exp(1j * ph1), n)
        R = np.fft.irfft(mag * np.exp(1j * (ph1 + width * (ph2 - ph1))), n)
        # l'enveloppe (periode P) est periodique : la somme reste periodique
        out[0] += L * env
        out[1] += R * env
    # niveau : RMS -18 dBFS puis limite douce
    rms = np.sqrt(np.mean(out ** 2))
    out *= 10 ** (-20 / 20) / max(rms, 1e-9)
    if st.get("babies") is not None:
        out += babies_layer(rng, root, minor, P, st["babies"])
    out = np.tanh(out * 1.05) / 1.05
    peak = np.max(np.abs(out))
    if peak > 0.89:
        out *= 0.89 / peak
    # P + X secondes : les X dernieres secondes reprennent exactement le debut
    xs = int(X * SR)
    return np.concatenate([out, out[:, :xs]], axis=1).astype(np.float32)


def loop_check(sig, sr=SR):
    """meme calcul que computeLoopPoints de Spacepad : renvoie (debut, fin) de la partie pleine en s"""
    W = max(64, int(0.05 * sr))
    nw = sig.shape[1] // W
    e = np.sqrt(np.mean(sig[:, :nw * W].reshape(2, nw, W) ** 2, axis=(0, 2)))
    thr = np.sort(e)[nw * 3 // 4] * 0.7
    a = 0
    while a < nw and e[a] < thr: a += 1
    b = nw - 1
    while b > a and e[b] < thr: b -= 1
    return a * W / sr, (b + 1) * W / sr, sig.shape[1] / sr


def write(path, sig, fmt, quality):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    try:
        import soundfile as sf     # sans ffmpeg (machines de construction Windows et Mac)
        if fmt in ("ogg", "wav"):
            sf.write(path, np.clip(sig.T, -1, 1), SR, format="OGG" if fmt == "ogg" else "WAV",
                     subtype="VORBIS" if fmt == "ogg" else "PCM_16",
                     **({"compression_level": max(0.0, min(1.0, 1 - quality / 10))} if fmt == "ogg" else {}))
            return
    except ImportError:
        pass
    pcm = (np.clip(sig.T, -1, 1) * 32767).astype("<i2").tobytes()
    codec = {"ogg": ["-c:a", "libvorbis", "-q:a", str(quality)],
             "mp3": ["-c:a", "libmp3lame", "-b:a", "192k"],
             "wav": ["-c:a", "pcm_s16le"]}[fmt]
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(SR), "-ac", "2", "-i", "-",
                    *codec, path], input=pcm, check=True)


# pads livres avec Spacepad, dans l'ordre ou ils apparaissent dans la Pad Library
FACTORY = ["Shekinah Glory", "Still Waters", "Cradle of Grace", "Holy of Holies", "Gentle Whisper", "Little Angels",
           "Ruach", "Selah", "Living Water", "Abide", "Hosanna", "Eden"]


def job(args):
    out, name, si, key, minor, period, xfade, fmt, quality = args
    st = STYLES[name]
    k = NOTES.index(key)
    for tryi in range(12):   # le hasard du mouvement peut creer un creux : on garde un tirage bien plein
        sig = render(36 + k, minor, st, period, xfade, seed=1000 * si + 50 * k + minor + 7919 * tryi)
        s, e, L = loop_check(sig)
        ok = s == 0 and abs(e - L) < 0.06
        if ok: break
    folder = os.path.join(out, name, "Minor" if minor else "Major")
    write(os.path.join(folder, f"{name} - {key}{'m' if minor else ''}.{fmt}"), sig, fmt, quality)
    return f"{name:18s} {key:2s}{'m' if minor else ' '} plein {s:.2f}-{e:.2f}/{L:.2f}s {'OK' if ok else 'ATTENTION'}", ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--styles", default=",".join(STYLES))
    ap.add_argument("--factory", action="store_true", help="les pads livres avec Spacepad (+ ordre.txt)")
    ap.add_argument("--keys", default=",".join(NOTES))
    ap.add_argument("--modes", default="major,minor")
    ap.add_argument("--period", type=float, default=24.0)
    ap.add_argument("--xfade", type=float, default=3.0)
    ap.add_argument("--fmt", default="ogg")
    ap.add_argument("--quality", type=int, default=4)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    styles = FACTORY if a.factory else a.styles.split(",")
    jobs = [(a.out, name, si, key, mode == "minor", a.period, a.xfade, a.fmt, a.quality)
            for si, name in enumerate(styles) for mode in a.modes.split(",") for key in a.keys.split(",")]
    bad = 0
    if a.jobs > 1:
        # Windows : des fils (les processus separes peuvent bloquer sous Windows) ; ailleurs : des processus
        if os.name == "nt":
            from multiprocessing.pool import ThreadPool as Pool
        else:
            from multiprocessing import Pool
        with Pool(a.jobs) as pool:
            for line, ok in pool.imap(job, jobs):
                print(line, flush=True); bad += not ok
    else:
        for j in jobs:
            line, ok = job(j); print(line, flush=True); bad += not ok
    if a.factory:
        with open(os.path.join(a.out, "ordre.txt"), "w") as f:
            f.write("\n".join(styles) + "\n")
    print(f"{len(jobs)} sons, {bad} a verifier")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
