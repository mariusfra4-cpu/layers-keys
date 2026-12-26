"""Retire la voix de l'intervenant en gardant la musique (piano, fond sonore).

Modèle MDX-Net « Kim_Vocal_2 » (projet Ultimate Vocal Remover, licence MIT) exécuté
avec onnxruntime sur le processeur : il prédit la voix, et le fond = mélange − voix.
Traitement par blocs de ~6 s pour garder une mémoire faible, avec annulation possible.
"""
from __future__ import annotations

import wave
from pathlib import Path

import numpy as np

from . import config

N_FFT = 7680
HOP = 1024
DIM_F = 3072
DIM_T = 256
COMPENSATE = 1.009
SR = 44100
CHUNK = HOP * (DIM_T - 1)          # échantillons par bloc
TRIM = N_FFT // 2
GEN = CHUNK - 2 * TRIM             # partie utile de chaque bloc
_WINDOW = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(N_FFT) / N_FFT)).astype(np.float32)

MODEL_FILE = "Kim_Vocal_2.onnx"


def model_path() -> Path:
    return config.MODELS_DIR / "separation" / MODEL_FILE


def available() -> bool:
    return model_path().exists()


def _stft(x: np.ndarray) -> np.ndarray:
    """x : [2, CHUNK] → [2, DIM_F, DIM_T] complexe (comme torch.stft center=True)."""
    pad = N_FFT // 2
    xp = np.pad(x, ((0, 0), (pad, pad)), mode="reflect")
    idx = np.arange(DIM_T)[:, None] * HOP + np.arange(N_FFT)[None, :]
    frames = xp[:, idx] * _WINDOW                        # [2, T, N_FFT]
    spec = np.fft.rfft(frames, axis=-1)[:, :, :DIM_F]    # [2, T, F]
    return spec.transpose(0, 2, 1)


def _istft(spec: np.ndarray) -> np.ndarray:
    """[2, DIM_F, DIM_T] complexe → [2, CHUNK]."""
    full = np.zeros((2, N_FFT // 2 + 1, DIM_T), dtype=np.complex64)
    full[:, :DIM_F] = spec
    frames = np.fft.irfft(full.transpose(0, 2, 1), n=N_FFT, axis=-1) * _WINDOW   # [2, T, N]
    length = N_FFT + HOP * (DIM_T - 1)
    out = np.zeros((2, length), dtype=np.float32)
    norm = np.zeros(length, dtype=np.float32)
    w2 = _WINDOW ** 2
    for t in range(DIM_T):
        s = t * HOP
        out[:, s:s + N_FFT] += frames[:, t]
        norm[s:s + N_FFT] += w2
    pad = N_FFT // 2
    out = out[:, pad:pad + CHUNK]
    norm = norm[pad:pad + CHUNK]
    return out / np.maximum(norm, 1e-8)


def _session(threads: int, gpu: bool):
    import onnxruntime as ort

    opts = ort.SessionOptions()
    opts.intra_op_num_threads = max(1, threads)
    opts.inter_op_num_threads = 1
    opts.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_ALL
    providers = ["CPUExecutionProvider"]
    if gpu:
        avail = ort.get_available_providers()
        for p in ("DmlExecutionProvider", "CUDAExecutionProvider"):
            if p in avail:
                providers.insert(0, p)
    return ort.InferenceSession(str(model_path()), opts, providers=providers)


def speech_regions(sentences: list[dict], duration: float) -> list[list[float]]:
    """Passages où l'intervenant parle (avec une petite marge), fusionnés s'ils sont proches."""
    iv = sorted([max(0.0, s["start"] - 0.35), min(duration + 1, s["end"] + 0.5)] for s in sentences)
    out: list[list[float]] = []
    for a, b in iv:
        if out and a - out[-1][1] <= 1.5:
            out[-1][1] = max(out[-1][1], b)
        else:
            out.append([a, b])
    return out


def _mask(start: int, length: int, regions: list[list[float]], fade: int) -> np.ndarray:
    """1 pendant la parole, 0 ailleurs, avec des fondus de `fade` échantillons."""
    t = np.arange(start, start + length, dtype=np.float64)
    m = np.zeros(length, dtype=np.float32)
    for a, b in regions:
        a, b = a * SR, b * SR
        if b + fade < start or a - fade > start + length:
            continue
        up = np.clip((t - (a - fade)) / fade, 0, 1)
        down = np.clip(((b + fade) - t) / fade, 0, 1)
        m = np.maximum(m, np.minimum(up, down).astype(np.float32))
    return m


def remove_voice(mix_wav: Path, out_wav: Path, regions: list[list[float]], cancel, progress,
                 out_channels: int = 2, threads: int | None = None, gpu: bool = False,
                 voice_wav: Path | None = None) -> None:
    """Lit `mix_wav` (stéréo 44,1 kHz) et écrit `out_wav` : le même son, sans la voix de l'intervenant
    pendant qu'il parle. Entre ses phrases, le son d'origine est gardé tel quel (piano intact).
    Lecture et écriture par blocs : la mémoire utilisée ne dépend pas de la durée du cours.
    Si `voice_wav` (voix déjà isolée par `isolate_voice`) est donné, le modèle n'est pas relancé."""
    fade = int(0.12 * SR)
    with wave.open(str(mix_wav), "rb") as src:
        if src.getnchannels() != 2 or src.getsampwidth() != 2 or src.getframerate() != SR:
            raise ValueError("format audio inattendu")
        n = src.getnframes()

        def read(a: int, b: int) -> np.ndarray:
            """Échantillons [a, b) ; zéros en dehors du fichier."""
            out = np.zeros((2, b - a), dtype=np.float32)
            lo, hi = max(0, a), min(n, b)
            if hi > lo:
                src.setpos(lo)
                d = np.frombuffer(src.readframes(hi - lo), dtype="<i2").reshape(-1, 2).T
                out[:, lo - a:lo - a + d.shape[1]] = d.astype(np.float32) / 32768.0
            return out

        vsrc = wave.open(str(voice_wav), "rb") if voice_wav else None

        def known_voice(a: int, b: int) -> np.ndarray:
            vsrc.setpos(a)
            d = np.frombuffer(vsrc.readframes(b - a), dtype="<i2").reshape(-1, 2).T
            out = np.zeros((2, b - a), dtype=np.float32)
            out[:, :d.shape[1]] = d.astype(np.float32) / 32768.0
            return out

        tmp = out_wav.with_suffix(".tmp.wav")
        try:
            _write(read, known_voice if vsrc else None, tmp, n, regions, fade, out_channels, threads, gpu, cancel, progress)
        except BaseException:
            tmp.unlink(missing_ok=True)
            raise
        finally:
            if vsrc:
                vsrc.close()
    tmp.replace(out_wav)


def _model_voice(read, i: int, L: int, state: dict) -> np.ndarray:
    """Voix prédite par le modèle pour les échantillons [i, i+L)."""
    if "sess" not in state:
        state["sess"] = _session(state["threads"] or config.cpu_threads(), state["gpu"])
        state["inp"] = state["sess"].get_inputs()[0].name
    spec = _stft(read(i - TRIM, i - TRIM + CHUNK))
    x = np.stack([spec[0].real, spec[0].imag, spec[1].real, spec[1].imag])[None]
    y = state["sess"].run(None, {state["inp"]: x.astype(np.float32)})[0][0]
    return _istft(np.stack([y[0] + 1j * y[1], y[2] + 1j * y[3]]))[:, TRIM:TRIM + L] * COMPENSATE


def isolate_voice(mix_wav: Path, voice_wav: Path, cancel, progress, threads: int | None = None,
                  gpu: bool = False) -> None:
    """Écrit la voix seule (sans piano ni musique) : la reconnaissance vocale la comprend bien mieux."""
    state = {"threads": threads, "gpu": gpu}
    with wave.open(str(mix_wav), "rb") as src:
        n = src.getnframes()

        def read(a: int, b: int) -> np.ndarray:
            out = np.zeros((2, b - a), dtype=np.float32)
            lo, hi = max(0, a), min(n, b)
            if hi > lo:
                src.setpos(lo)
                d = np.frombuffer(src.readframes(hi - lo), dtype="<i2").reshape(-1, 2).T
                out[:, lo - a:lo - a + d.shape[1]] = d.astype(np.float32) / 32768.0
            return out

        tmp = voice_wav.with_suffix(".tmp.wav")
        try:
            with wave.open(str(tmp), "wb") as dst:
                dst.setnchannels(2)
                dst.setsampwidth(2)
                dst.setframerate(SR)
                total = max(1, -(-n // GEN))
                for k, i in enumerate(range(0, n, GEN)):
                    if cancel():
                        raise InterruptedError
                    L = min(GEN, n - i)
                    mix = read(i, i + L)
                    if np.abs(mix).max() < 1e-4:  # silence complet : rien à calculer
                        voice = np.zeros_like(mix)
                    else:
                        voice = _model_voice(read, i, L, state)
                    dst.writeframes((np.clip(voice.T, -1, 1) * 32767).astype("<i2").tobytes())
                    progress((k + 1) / total)
        except BaseException:
            tmp.unlink(missing_ok=True)
            raise
    tmp.replace(voice_wav)


def _write(read, known_voice, tmp: Path, n: int, regions, fade: int, out_channels: int, threads, gpu: bool,
           cancel, progress) -> None:
    state = {"threads": threads, "gpu": gpu}
    with wave.open(str(tmp), "wb") as dst:
        dst.setnchannels(out_channels)
        dst.setsampwidth(2)
        dst.setframerate(SR)
        total = max(1, -(-n // GEN))
        for k, i in enumerate(range(0, n, GEN)):
            if cancel():
                raise InterruptedError
            L = min(GEN, n - i)
            mix = read(i, i + L)
            m = _mask(i, L, regions, fade)
            if m.any():
                voice = known_voice(i, i + L) if known_voice else _model_voice(read, i, L, state)
                mix = mix - voice * m
            if out_channels == 1:
                mix = mix.mean(axis=0, keepdims=True)
            dst.writeframes((np.clip(mix.T, -1, 1) * 32767).astype("<i2").tobytes())
            progress((k + 1) / total)
