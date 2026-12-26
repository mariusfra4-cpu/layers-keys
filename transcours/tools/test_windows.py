"""Test de l'installation sur un vrai Windows (lancé par GitHub Actions après l'installation silencieuse).

Vérifie, avec le Python et les modèles installés : traduction, voix française, ffmpeg,
reconnaissance vocale et serveur local de l'interface.
"""
import sys
import tempfile
import threading
import time
import urllib.request
import wave
from pathlib import Path

APP = Path(sys.argv[1])
sys.path.insert(0, str(APP))
import os  # noqa: E402

os.environ["TRANSCOURS_DATA"] = tempfile.mkdtemp()

import numpy as np  # noqa: E402

from transcours import config, media, pipeline  # noqa: E402

work = Path(tempfile.mkdtemp())
print("Qualités installées :", config.installed_qualities())
assert "equilibre" in config.installed_qualities()

t = time.time()
tr = pipeline.Translator()
fr = tr.translate(["Welcome to this piano lesson. Today we will learn a new chord."], "eng_Latn",
                  lambda: False, lambda x: None)
print("Traduction :", fr, round(time.time() - t, 1), "s")
assert fr[0] and "piano" in fr[0].lower()
assert "accord" in fr[0].lower(), "la 2e phrase a été oubliée"

from piper_tts import PiperVoice  # noqa: E402

voice = PiperVoice.load(str(config.MODELS_DIR / "voix" / config.VOICES["homme"]["file"]))
audio = pipeline._synth(voice, fr[0], 1.0)
sr = voice.config.sample_rate
with wave.open(str(work / "voix.wav"), "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(sr)
    w.writeframes((np.clip(audio, -1, 1) * 32767).astype("<i2").tobytes())
print("Voix française :", round(len(audio) / sr, 1), "s")

media.run_ffmpeg(["-i", str(work / "voix.wav"), "-ac", "1", "-ar", "16000", str(work / "audio16k.wav")])
info = media.probe(work / "voix.wav")
tx = pipeline.transcribe(work, info["duration"], lambda: False, lambda x: None)
print("Reconnaissance :", tx["lang"], [s["text"] for s in tx["sentences"]])
assert tx["lang"] == "fr" and tx["sentences"]

# Retrait de la voix : voix française + note de piano tenue → la voix doit presque disparaître
from transcours import separation  # noqa: E402

assert separation.available(), "modèle de retrait de la voix absent"
media.run_ffmpeg(["-i", str(work / "voix.wav"), "-f", "lavfi", "-i", "sine=frequency=262:duration=20",
                  "-filter_complex", "[0:a]aresample=44100,apad[v];[1:a]volume=0.2[p];[v][p]amix=inputs=2:duration=shortest:normalize=0",
                  "-ac", "2", "-ar", "44100", "-c:a", "pcm_s16le", str(work / "mix44.wav")])
t = time.time()
separation.isolate_voice(work / "mix44.wav", work / "voix44.wav", lambda: False, lambda x: None)
separation.remove_voice(work / "mix44.wav", work / "fond.wav", [[0, 30]], lambda: False, lambda x: None,
                        voice_wav=work / "voix44.wav")


def _rms(p):
    with wave.open(str(p)) as w:
        return float(np.sqrt(np.mean((np.frombuffer(w.readframes(w.getnframes()), "<i2") / 32768.0) ** 2)))


print("Retrait de la voix :", round(time.time() - t, 1), "s ; mélange", round(_rms(work / "mix44.wav"), 4),
      "fond", round(_rms(work / "fond.wav"), 4), "voix isolée", round(_rms(work / "voix44.wav"), 4))
assert _rms(work / "voix44.wav") > 0.02 and _rms(work / "fond.wav") < _rms(work / "mix44.wav")

from transcours.library import Library  # noqa: E402
from transcours.server import create_app  # noqa: E402
from werkzeug.serving import make_server  # noqa: E402

srv = make_server("127.0.0.1", 8799, create_app(Library()), threaded=True)
threading.Thread(target=srv.serve_forever, daemon=True).start()
page = urllib.request.urlopen("http://127.0.0.1:8799/").read().decode("utf-8")
state = urllib.request.urlopen("http://127.0.0.1:8799/api/state").read()
assert "Transcours" in page and b"items" in state
srv.shutdown()
print("TOUS LES TESTS WINDOWS SONT PASSÉS")
