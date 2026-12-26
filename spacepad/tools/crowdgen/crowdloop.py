#!/usr/bin/env python3
# Spacepad : rend un crowd enregistré « sans fin » : niveau régulier (plus de passages qui baissent),
# jointure fondue, et les 3 premières secondes recopiées à la fin pour que Spacepad le fasse tourner en entier.
#   python3 crowdloop.py <fichier.ogg> [...]      (le fichier est remplacé)
import sys
import numpy as np
import soundfile as sf

X = 3.0
MIN_LEN = 20.0


def level(x, sr, win=1.5):
    """niveau RMS glissant (circulaire) en échantillons"""
    m = (x ** 2).mean(0)
    w = int(win * sr)
    c = np.concatenate([m[-w:], m, m[:w]])
    cs = np.cumsum(np.concatenate([[0], c]))
    r = (cs[2 * w:] - cs[:-2 * w])[: len(m)] / (2 * w)
    return np.sqrt(r + 1e-12)


def trim(y, sr):
    """on enlève le début qui monte et la fin qui s'éteint (plus de 8 dB sous le niveau plein)"""
    m = (y ** 2).mean(0)
    w = int(0.25 * sr)
    nw = len(m) // w
    if nw < 8:
        return y
    r = np.sqrt(np.array([m[i * w:(i + 1) * w].mean() for i in range(nw)]) + 1e-12)
    full = np.percentile(r, 75)
    ok = np.where(r > full * 10 ** (-8 / 20))[0]
    a, b = ok[0] * w, (ok[-1] + 1) * w
    return y[:, a:b] if b - a > 2 * sr else y


def make_loop(y, sr):
    y = trim(y, sr)
    n = len(y[0])
    xs = int(X * sr)
    # son trop court : on le superpose à lui-même (décalé) pour faire une texture continue d'au moins 20 s
    if n < MIN_LEN * sr:
        reps = int(np.ceil(MIN_LEN * sr / n)) + 1
        hop = int(n * 0.5)
        out = np.zeros((2, hop * (reps * 2) + n))
        win = np.sin(np.linspace(0, np.pi, n)) ** 2
        for k in range(reps * 2):
            out[:, k * hop:k * hop + n] += y * win
        y = out[:, n:-n]
        n = len(y[0])
    xs = min(xs, n // 4)
    # jointure : la fin se fond dans le début (puissance constante)
    t = np.linspace(0, 1, xs)
    fin, fout = np.sin(t * np.pi / 2), np.cos(t * np.pi / 2)
    body = y[:, : n - xs].copy()
    body[:, :xs] = y[:, :xs] * fin + y[:, n - xs:] * fout
    # niveau régulier : on remonte les passages qui baissent (jusqu'à +12 dB), on calme les pics (jusqu'à -6 dB)
    lv = level(body, sr)
    target = np.median(lv)
    g = np.clip(target / lv, 0.5, 4.0)
    k = int(0.5 * sr)
    gg = np.concatenate([g[-k:], g, g[:k]])
    ker = np.hanning(2 * k + 1); ker /= ker.sum()
    g = np.convolve(gg, ker, "same")[k:-k]
    body *= g
    # il reste des trous (son qui s'arrête par moments) : on le superpose à lui-même, décalé d'une demi-boucle
    if dip(body, sr) > 6.0:
        body = (body + np.roll(body, body.shape[1] // 2, axis=1) + np.roll(body, body.shape[1] // 3, axis=1)) / np.sqrt(3)
    peak = np.max(np.abs(body))
    if peak > 0.89:
        body *= 0.89 / peak
    return np.concatenate([body, body[:, :xs]], axis=1)


def dip(x, sr):
    m = x.mean(0)
    w = sr
    r = np.array([np.sqrt(np.mean(m[i * w:(i + 1) * w] ** 2)) + 1e-9 for i in range(len(m) // w)])
    db = 20 * np.log10(r)
    return np.median(db) - db.min()


for p in sys.argv[1:]:
    y, sr = sf.read(p, always_2d=True)
    y = y.T
    if y.shape[0] == 1:
        y = np.vstack([y, y])
    y = y[:2]
    before = dip(y, sr)
    z = make_loop(y, sr)
    zt = z.T.astype(np.float32)
    with sf.SoundFile(p, "w", sr, 2, format="OGG", subtype="VORBIS") as f:
        for i in range(0, len(zt), 32768):          # écrit par morceaux (libsndfile n'aime pas les gros blocs en Vorbis)
            f.write(zt[i:i + 32768])
    print(f"{p.split('/')[-1]:28s} {len(y[0]) / sr:5.1f}s -> {len(z[0]) / sr:5.1f}s  creux {before:4.1f} -> {dip(z, sr):4.1f} dB")
