"""Tests rapides (sans modèles d'IA) : python -m pytest tests"""
import wave
from pathlib import Path

import numpy as np

from transcours import pipeline


def test_fmt_ts():
    assert pipeline.fmt_ts(3725.5) == "01:02:05.500"
    assert pipeline.fmt_ts(1.25, ",") == "00:00:01,250"


def test_words_to_sentences_splits_on_punctuation_and_pauses():
    words = [
        {"start": 0.0, "end": 0.5, "word": " Hello"},
        {"start": 0.5, "end": 1.2, "word": " everyone."},
        {"start": 1.3, "end": 1.8, "word": " Today"},
        {"start": 1.8, "end": 2.4, "word": " we"},
        {"start": 5.0, "end": 5.5, "word": " start."},
    ]
    s = pipeline.words_to_sentences(words)
    assert [x["text"] for x in s] == ["Hello everyone.", "Today we", "start."]
    assert s[0]["start"] == 0.0 and s[0]["end"] == 1.2


def test_wav_chunks_keeps_every_sample(tmp_path: Path, monkeypatch):
    monkeypatch.setattr(pipeline, "CHUNK_SECONDS", 25)
    sr = 16000
    sig = (np.sin(np.arange(sr * 61) / 10) * 8000).astype("<i2")
    sig[sr * 20: sr * 21] = 0  # un silence où couper
    f = tmp_path / "a.wav"
    with wave.open(str(f), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(sig.tobytes())
    chunks = list(pipeline._wav_chunks(f))
    assert sum(len(c) for c in chunks) == len(sig)
    assert len(chunks) >= 3


def test_split_sentences_keeps_abbreviations_together():
    assert pipeline.split_sentences("Welcome to this piano lesson. Today we will learn a new chord.") == [
        "Welcome to this piano lesson.", "Today we will learn a new chord."]
    assert pipeline.split_sentences("Mr. Smith plays the scale. Then he moves on!") == [
        "Mr. Smith plays the scale.", "Then he moves on!"]
    assert pipeline.split_sentences("Un seul passage sans point") == ["Un seul passage sans point"]


def test_translate_redoes_passages_that_lost_a_sentence():
    t = pipeline.Translator.__new__(pipeline.Translator)
    calls = []

    def fake(texts, *a):
        calls.append(list(texts))
        # 1er passage : le « modèle » oublie la 2e phrase ; ensuite il traduit phrase par phrase
        return ["Bienvenue." if x.startswith("Welcome") and "Today" in x else f"FR[{x}]" for x in texts]

    t._translate = fake
    out = t.translate(["Welcome to this piano lesson. Today we will learn a new chord."], "eng_Latn",
                      lambda: False, lambda x: None)
    assert out == ["FR[Welcome to this piano lesson.] FR[Today we will learn a new chord.]"]
    assert len(calls) == 2


def test_separation_stft_roundtrip_and_mask():
    from transcours import separation as S

    x = (np.random.default_rng(0).standard_normal((2, S.CHUNK)) * 0.1).astype(np.float32)
    spec = S._stft(x)
    assert spec.shape == (2, S.DIM_F, S.DIM_T)
    # sans les fréquences au-dessus de DIM_F, le signal (bruit large bande) reste presque identique
    y = S._istft(spec)
    inner = slice(S.TRIM, S.CHUNK - S.TRIM)
    err = np.sqrt(np.mean((x[:, inner] - y[:, inner]) ** 2)) / np.sqrt(np.mean(x[:, inner] ** 2))
    assert err < 0.5
    m = S._mask(0, S.SR * 4, [[1.0, 2.0]], int(0.1 * S.SR))
    assert m[int(0.5 * S.SR)] == 0 and m[int(1.5 * S.SR)] == 1 and m[int(3 * S.SR)] == 0
    assert S.speech_regions([{"start": 1, "end": 2}, {"start": 2.5, "end": 3}], 10) == [[0.65, 3.5]]
