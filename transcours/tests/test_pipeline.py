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
