#!/usr/bin/env python3
# Spacepad by JB Praise : fabrique les crowds livrés avec Spacepad (sons originaux, faits par calcul).
#
# Chaque crowd est construit dans un tampon circulaire de P secondes (événements placés modulo P,
# réverbération circulaire) : il est exactement périodique, sans aucun silence ni creux. On ajoute
# ensuite les 3 premières secondes à la fin ; Spacepad reconnaît ces sons et les fait tourner sans fin.
#
#   python3 crowdgen.py <dossier de sortie> [--only "Prayer Murmur,..."] [--jobs N]
#
# Sortie : <dossier>/Spacepad Crowds/Spacepad/<Catégorie>/<Nom>.ogg
import argparse, os, sys
import numpy as np
from scipy.signal import lfilter, butter, sosfilt

SR = 44100
P = 40.0          # période (s)
X = 3.0           # reprise du début à la fin (s)

# --------------------------------------------------------------------------------------------
# outils
# --------------------------------------------------------------------------------------------
def resonator(f, bw):
    """filtre résonant à 2 pôles (formant)"""
    r = np.exp(-np.pi * bw / SR)
    th = 2 * np.pi * f / SR
    return [1 - r], [1, -2 * r * np.cos(th), r * r]


VOWELS = {   # F1, F2, F3 (Hz), voix d'homme ; les voix de femme sont montées de ~17 %
    "a": (730, 1090, 2440), "e": (530, 1840, 2480), "i": (300, 2200, 2950),
    "o": (570, 840, 2410), "u": (330, 870, 2240), "eu": (480, 1350, 2400), "ou": (350, 800, 2300),
}


def formants(src, vowel, scale=1.0, gains=(1.0, 0.55, 0.25)):
    out = np.zeros_like(src)
    for f, g, bw in zip(VOWELS[vowel], gains, (90, 110, 160)):
        b, a = resonator(f * scale, bw * scale)
        out += g * lfilter(b, a, src)
    return out


def glottal(f0, n, rng, jitter=0.01, breath=0.08):
    """source voisée : impulsions douces à la hauteur f0 (tableau ou nombre), un peu de souffle"""
    f0 = np.broadcast_to(np.asarray(f0, float), (n,)) * (1 + jitter * rng.standard_normal(n).cumsum() / np.sqrt(n))
    ph = np.cumsum(f0 / SR)
    saw = 2 * (ph % 1.0) - 1
    src = np.diff(np.concatenate([[0], np.maximum(saw, 0) ** 2]))     # pente douce, riche en harmoniques
    src = lfilter([1], [1, -0.97], src)                                # spectre qui descend (voix naturelle)
    return src / (np.std(src) + 1e-9) + breath * rng.standard_normal(n)


def place(buf, sig, start, pan=0.0, gain=1.0):
    """ajoute sig (mono) dans le tampon circulaire stéréo buf, à start (échantillons), avec un pan -1..1"""
    n = len(sig)
    idx = (np.arange(n) + start) % buf.shape[1]
    lg, rg = np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)
    np.add.at(buf[0], idx, sig * gain * lg)
    np.add.at(buf[1], idx, sig * gain * rg)


def hann_env(n, a=0.25):
    e = np.ones(n)
    k = max(1, int(n * a))
    w = np.sin(np.linspace(0, np.pi / 2, k)) ** 2
    e[:k] = w
    e[-k:] = w[::-1]
    return e


def circ_reverb(x, rng, t60=2.2, wet=0.35, pre=0.02, lp=6000):
    """réverbération circulaire (garde la période exacte)"""
    n = x.shape[1]
    L = min(n, int(t60 * SR * 1.2))
    t = np.arange(L) / SR
    out = np.empty_like(x)
    sos = butter(2, lp, "low", fs=SR, output="sos")
    for ch in range(2):
        ir = rng.standard_normal(L) * np.exp(-6.9 * t / t60)
        ir[: int(pre * SR)] = 0
        ir = sosfilt(sos, ir)
        ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
        irf = np.zeros(n); irf[:L] = ir
        w = np.fft.irfft(np.fft.rfft(x[ch]) * np.fft.rfft(irf), n)
        out[ch] = (1 - wet) * x[ch] + wet * w
    return out


def circ_filter(x, sos):
    """filtre appliqué deux fois de suite (le régime établi recouvre la jointure) : reste périodique"""
    n = x.shape[1]
    y = sosfilt(sos, np.concatenate([x, x], axis=1), axis=1)
    return y[:, n:]


def finish(x, rms_db=-20.0, width=1.0):
    mid, side = (x[0] + x[1]) / 2, (x[0] - x[1]) / 2 * width
    x = np.stack([mid + side, mid - side])
    rms = np.sqrt(np.mean(x ** 2))
    x *= 10 ** (rms_db / 20) / max(rms, 1e-9)
    x = np.tanh(x * 1.1) / 1.1
    peak = np.max(np.abs(x))
    if peak > 0.89:
        x *= 0.89 / peak
    xs = int(X * SR)
    return np.concatenate([x, x[:, :xs]], axis=1).astype(np.float32)


def steady_check(x):
    """niveau régulier : aucune fenêtre d'une seconde à plus de 4 dB sous la médiane"""
    m = x.mean(0)
    w = SR
    r = np.array([np.sqrt(np.mean(m[i * w:(i + 1) * w] ** 2)) + 1e-9 for i in range(len(m) // w)])
    db = 20 * np.log10(r)
    return float(np.median(db) - db.min())


# --------------------------------------------------------------------------------------------
# les voix
# --------------------------------------------------------------------------------------------
def syllable(rng, f0, dur, vowel, scale, whisper=False):
    n = int(dur * SR)
    contour = f0 * (1 + 0.06 * np.sin(np.linspace(0, np.pi * rng.uniform(0.5, 1.5), n)) - 0.05 * np.linspace(0, 1, n))
    src = rng.standard_normal(n) if whisper else glottal(contour, n, rng)
    s = formants(src, vowel, scale)
    return s * hann_env(n, 0.3)


def speech_layer(rng, n, voices, rate=(3.0, 5.0), whisper=False, pitch=(95, 240), spread=0.8, pause=(0.4, 1.4), level=1.0):
    """voix qui parlent ou prient à voix basse : syllabes enchaînées, petites pauses, hauteurs variées"""
    buf = np.zeros((2, n))
    names = list(VOWELS)
    for v in range(voices):
        female = rng.random() < 0.5
        f0 = rng.uniform(165, pitch[1]) if female else rng.uniform(pitch[0], 140)
        scale = rng.uniform(1.12, 1.22) if female else rng.uniform(0.95, 1.05)
        pan = rng.uniform(-spread, spread)
        g = level * rng.uniform(0.4, 1.0)
        t = rng.uniform(0, n)
        end = t + n
        while t < end:
            k = rng.integers(3, 9)                         # une phrase de quelques syllabes
            for _ in range(k):
                d = 1.0 / rng.uniform(*rate)
                place(buf, syllable(rng, f0 * rng.uniform(0.92, 1.1), d * 1.25, names[rng.integers(len(names))], scale, whisper),
                      int(t), pan, g)
                t += d * SR
            t += rng.uniform(*pause) * SR
    return buf


def sung_layer(rng, n, notes, voices_per_note, vowel_set=("a", "o", "ou"), spread=0.9, vib=5.0):
    """assemblée qui chante des notes tenues (ooh / aah), chaque voix un peu différente"""
    buf = np.zeros((2, n))
    t = np.arange(n) / SR
    for midi in notes:
        for _ in range(voices_per_note):
            female = midi >= 60
            f0 = 440 * 2 ** ((midi - 69) / 12) * 2 ** (rng.normal(0, 8) / 1200)
            # vibrato et souffle lents, périodiques sur P (nombres entiers de cycles)
            vr = round(rng.uniform(4.5, 5.8) * P) / P
            dr = round(rng.uniform(0.05, 0.2) * P) / P
            contour = f0 * (1 + 0.004 * np.sin(2 * np.pi * vr * t + rng.uniform(0, 6.3)) * (0.6 + 0.4 * np.sin(2 * np.pi * dr * t)))
            ph = np.cumsum(contour / SR)
            ph -= ph[-1] * t / t[-1] * 0                   # la hauteur moyenne garde un nombre entier de périodes ci-dessous
            cycles = round(ph[-1]); ph *= cycles / ph[-1]  # boucle exacte de la phase
            saw = 2 * (ph % 1.0) - 1
            src = lfilter([1], [1, -0.97], np.diff(np.concatenate([[0], np.maximum(saw, 0) ** 2])))
            src = src / (np.std(src) + 1e-9) + 0.12 * rng.standard_normal(n)
            vowel = vowel_set[rng.integers(len(vowel_set))]
            s = formants(np.concatenate([src, src]), vowel, 1.17 if female else 1.0)[n:]   # régime établi
            amp = 0.75 + 0.25 * np.sin(2 * np.pi * round(rng.uniform(0.05, 0.15) * P) / P * t + rng.uniform(0, 6.3))
            place(buf, s * amp, 0, rng.uniform(-spread, spread), rng.uniform(0.5, 1.0))
    return buf


def claps_layer(rng, n, clappers, rate=(2.5, 4.5), spread=1.0):
    """applaudissements réguliers : chaque personne tape à son rythme, chaque claquement un peu différent"""
    buf = np.zeros((2, n))
    for _ in range(clappers):
        fc = rng.uniform(900, 2400)
        sos = butter(2, [fc * 0.55, fc * 1.6], "band", fs=SR, output="sos")
        pan = rng.uniform(-spread, spread)
        g = rng.uniform(0.3, 1.0)
        per = 1.0 / rng.uniform(*rate)
        t = rng.uniform(0, per) * SR
        while t < n:
            m = int(rng.uniform(0.006, 0.014) * SR)
            c = sosfilt(sos, rng.standard_normal(m + 200))[:m + 200]
            c *= np.exp(-np.arange(m + 200) / (m * 0.35))
            place(buf, c, int(t), pan, g * rng.uniform(0.7, 1.0))
            t += per * SR * rng.uniform(0.9, 1.1)
    return buf


def cheers_layer(rng, n, count, spread=1.0):
    """cris de joie : « ooh », « yeah », sifflets légers, répartis partout"""
    buf = np.zeros((2, n))
    for _ in range(count):
        female = rng.random() < 0.5
        f0 = rng.uniform(220, 420) if female else rng.uniform(140, 260)
        d = rng.uniform(0.5, 1.6)
        m = int(d * SR)
        contour = f0 * (1 + 0.25 * np.sin(np.linspace(0, np.pi, m)))       # monte puis redescend
        s = formants(glottal(contour, m, rng, breath=0.25), ["o", "e", "a", "ou"][rng.integers(4)], 1.17 if female else 1.0)
        place(buf, s * hann_env(m, 0.3), int(rng.uniform(0, n)), rng.uniform(-spread, spread), rng.uniform(0.2, 0.7))
        if rng.random() < 0.06:                                               # sifflet
            w = int(rng.uniform(0.3, 0.8) * SR)
            ft = rng.uniform(1800, 2600) * (1 + 0.15 * np.sin(np.linspace(0, np.pi, w)))
            place(buf, np.sin(2 * np.pi * np.cumsum(ft) / SR) * hann_env(w, 0.2) * 0.3, int(rng.uniform(0, n)), rng.uniform(-1, 1), 0.25)
    return buf


def room_noise(rng, n, level, lp=900):
    """rumeur de salle (bruit rose doux)"""
    w = rng.standard_normal((2, n))
    f = np.fft.rfftfreq(n, 1 / SR)
    shape = 1 / np.sqrt(np.maximum(f, 20)) / np.sqrt(1 + (f / lp) ** 4)
    return np.stack([np.fft.irfft(np.fft.rfft(w[c]) * shape, n) for c in range(2)]) * level / 0.01


def norm(x):
    return x / (np.sqrt(np.mean(x ** 2)) + 1e-12)


# --------------------------------------------------------------------------------------------
# les crowds
# --------------------------------------------------------------------------------------------
def prayer_murmur(rng, n):
    # prière : voix basses qui prient ensemble, au centre, très douces
    v = speech_layer(rng, n, 22, rate=(2.6, 4.0), spread=0.35, pause=(0.3, 1.0))
    w = speech_layer(rng, n, 10, rate=(3.0, 4.5), whisper=True, spread=0.35, pause=(0.6, 1.6))
    x = norm(v) + 0.35 * norm(w) + 0.25 * norm(room_noise(rng, n, 1))
    x = circ_filter(x, butter(2, [90, 3800], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=2.0, wet=0.4), dict(rms=-22, width=0.45)


def whispered_prayer(rng, n):
    w = speech_layer(rng, n, 16, rate=(3.0, 4.5), whisper=True, spread=0.4, pause=(0.5, 1.4))
    x = circ_filter(norm(w), butter(2, [200, 5000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=1.6, wet=0.35), dict(rms=-24, width=0.5)


def intercession(rng, n):
    # assemblée qui prie à voix haute, plus nombreuse, un peu plus large
    v = speech_layer(rng, n, 60, rate=(3.2, 5.0), spread=0.7, pause=(0.2, 0.8))
    x = norm(v) + 0.3 * norm(room_noise(rng, n, 1, lp=700))
    x = circ_filter(x, butter(2, [100, 4200], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=2.6, wet=0.45), dict(rms=-21, width=0.7)


def worship_voices(rng, n):
    # séance worship : l'assemblée tient une note (fondamentale et quinte, sans tierce : va en majeur comme en mineur)
    notes = [48, 55, 60, 67, 72]               # Do : C3 G3 C4 G4 C5
    s = sung_layer(rng, n, notes, 7, vowel_set=("a", "o", "ou"))
    x = norm(s) + 0.12 * norm(room_noise(rng, n, 1, lp=600))
    x = circ_filter(x, butter(2, [80, 6000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=3.2, wet=0.5), dict(rms=-21, width=0.85)


def worship_ooh(rng, n):
    notes = [48, 55, 60, 67]
    s = sung_layer(rng, n, notes, 6, vowel_set=("ou", "o"), spread=0.7)
    x = circ_filter(norm(s), butter(2, [80, 4000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=3.6, wet=0.55), dict(rms=-22, width=0.8)


def worship_hall(rng, n):
    # salle de louange entre deux chants : voix douces, quelques applaudissements, rumeur
    v = speech_layer(rng, n, 30, rate=(3.0, 4.6), spread=0.9, pause=(0.4, 1.2))
    c = claps_layer(rng, n, 10, rate=(1.5, 3.0))
    x = norm(v) + 0.35 * norm(c) + 0.3 * norm(room_noise(rng, n, 1))
    x = circ_filter(x, butter(2, [90, 6000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=2.8, wet=0.45), dict(rms=-22, width=0.9)


def stadium_crowd(rng, n):
    # stade : des centaines de voix, rumeur large, cris, applaudissements
    v = speech_layer(rng, n, 140, rate=(3.5, 6.0), spread=1.0, pause=(0.1, 0.5))
    ch = cheers_layer(rng, n, int(P * 7))
    c = claps_layer(rng, n, 60, rate=(3.0, 5.0))
    x = norm(v) + 0.6 * norm(ch) + 0.45 * norm(c) + 0.5 * norm(room_noise(rng, n, 1, lp=1200))
    x = circ_filter(x, butter(2, [70, 7000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=3.0, wet=0.5, pre=0.04), dict(rms=-19, width=1.0)


def live_crowd(rng, n):
    # public de concert : beaucoup de voix, cris de joie, applaudissements nourris
    v = speech_layer(rng, n, 70, rate=(3.5, 5.5), spread=1.0, pause=(0.2, 0.7))
    ch = cheers_layer(rng, n, int(P * 4))
    c = claps_layer(rng, n, 45, rate=(3.0, 4.8))
    x = 0.8 * norm(v) + 0.55 * norm(ch) + 0.8 * norm(c) + 0.3 * norm(room_noise(rng, n, 1))
    x = circ_filter(x, butter(2, [80, 8000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=2.4, wet=0.4), dict(rms=-19, width=1.0)


def crowd_cheer(rng, n):
    ch = cheers_layer(rng, n, int(P * 12))
    v = speech_layer(rng, n, 60, rate=(4.0, 6.0), spread=1.0, pause=(0.1, 0.4))
    x = norm(ch) + 0.5 * norm(v) + 0.3 * norm(room_noise(rng, n, 1, lp=1500))
    x = circ_filter(x, butter(2, [90, 7000], "band", fs=SR, output="sos"))
    return circ_reverb(x, rng, t60=2.8, wet=0.45), dict(rms=-19, width=1.0)


def steady_applause(rng, n):
    c = claps_layer(rng, n, 80, rate=(3.0, 5.0))
    x = norm(c) + 0.15 * norm(room_noise(rng, n, 1, lp=1500))
    return circ_reverb(x, rng, t60=1.8, wet=0.35), dict(rms=-20, width=1.0)


CROWDS = [
    # (catégorie, nom, fonction)  — un nom qui finit par « - C » suit la tonalité du pad
    ("Prayer", "Prayer Murmur", prayer_murmur),
    ("Prayer", "Whispered Prayer", whispered_prayer),
    ("Prayer", "Intercession", intercession),
    ("Worship", "Worship Voices - C", worship_voices),
    ("Worship", "Worship Ooh - C", worship_ooh),
    ("Worship", "Worship Hall", worship_hall),
    ("Live", "Stadium Crowd", stadium_crowd),
    ("Live", "Live Crowd", live_crowd),
    ("Live", "Crowd Cheer", crowd_cheer),
    ("Live", "Steady Applause", steady_applause),
]


def write(path, sig):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    import soundfile as sf
    sf.write(path, sig.T, SR, format="OGG", subtype="VORBIS")


def job(a):
    out, cat, name, fn, seed = a
    rng = np.random.default_rng(seed)
    n = int(P * SR)
    x, opt = fn(rng, n)
    sig = finish(x, opt["rms"], opt["width"])
    dip = steady_check(sig[:, :n])
    path = os.path.join(out, "Spacepad Crowds", "Spacepad", cat, name + ".ogg")
    write(path, sig)
    return f"{name:22s} {sig.shape[1] / SR:5.1f}s  creux max {dip:4.1f} dB  {'OK' if dip < 4.5 else 'A VERIFIER'}", dip < 4.5


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    a = ap.parse_args()
    only = [s.strip() for s in a.only.split(",") if s.strip()]
    jobs = [(a.out, c, nme, f, 1000 + i) for i, (c, nme, f) in enumerate(CROWDS) if not only or nme in only]
    from multiprocessing.pool import ThreadPool, Pool
    pool = (ThreadPool if os.name == "nt" else Pool)(max(1, a.jobs))
    res = pool.map(job, jobs)
    ok = True
    for line, good in res:
        print(line); ok &= good
    print(f"{len(res)} crowds, {'tout est en boucle sans creux' if ok else 'a verifier'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
