"""Chemins, réglages et limites de ressources de Transcours."""
from __future__ import annotations

import json
import logging
import logging.handlers
import os
import sys
import threading
from pathlib import Path

APP_NAME = "Transcours"
PORT = 8765

# Dossier de l'application (celui qui contient le paquet `transcours`).
APP_DIR = Path(__file__).resolve().parent.parent
MODELS_DIR = Path(os.environ.get("TRANSCOURS_MODELS", APP_DIR / "modeles"))
DATA_DIR = Path(os.environ.get("TRANSCOURS_DATA", APP_DIR / "donnees"))
WORK_DIR = DATA_DIR / "cours"
LOG_DIR = DATA_DIR / "journaux"
LIBRARY_FILE = DATA_DIR / "bibliotheque.json"
SETTINGS_FILE = DATA_DIR / "reglages.json"
WEB_DIR = Path(__file__).resolve().parent / "web"

VOICES = {
    "homme": {"file": "fr_FR-tom-medium.onnx", "label": "Voix française — homme"},
    "femme": {"file": "fr_FR-siwis-medium.onnx", "label": "Voix française — femme"},
}

# Qualité de transcription : nom du modèle Whisper.
QUALITIES = {
    "rapide": {"model": "base", "label": "Rapide"},
    "equilibre": {"model": "small", "label": "Équilibré (recommandé)"},
    "precis": {"model": "medium", "label": "Précis (plus lent)"},
}

DEFAULT_SETTINGS = {
    "voice": "homme",
    "quality": "equilibre",
    "original_volume": 0.45,  # piano, musique… PENDANT que la voix française parle ; plein volume sinon
    "remove_voice": True,  # retire la voix de l'intervenant du son d'origine (garde la musique)
    "use_gpu": False,
    "cpu_share": "moitie",  # « moitie » ou « max » des cœurs du processeur
}

VIDEO_EXTS = {".mp4", ".m4v", ".mkv", ".mov", ".avi", ".webm", ".wmv", ".flv", ".mpg", ".mpeg", ".ts"}
AUDIO_EXTS = {".mp3", ".m4a", ".wav", ".aac", ".ogg", ".flac", ".opus", ".wma"}
MEDIA_EXTS = VIDEO_EXTS | AUDIO_EXTS

_settings_lock = threading.Lock()


def ensure_dirs() -> None:
    for d in (DATA_DIR, WORK_DIR, LOG_DIR):
        d.mkdir(parents=True, exist_ok=True)


def setup_logging() -> None:
    ensure_dirs()
    handler = logging.handlers.RotatingFileHandler(
        LOG_DIR / "transcours.log", maxBytes=2_000_000, backupCount=3, encoding="utf-8"
    )
    handler.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(name)s: %(message)s"))
    root = logging.getLogger()
    root.setLevel(logging.INFO)
    root.addHandler(handler)
    if sys.stdout and sys.stdout.isatty():
        root.addHandler(logging.StreamHandler())


def load_settings() -> dict:
    with _settings_lock:
        s = dict(DEFAULT_SETTINGS)
        try:
            s.update(json.loads(SETTINGS_FILE.read_text(encoding="utf-8")))
        except (OSError, ValueError):
            pass
        return s


def save_settings(new: dict) -> dict:
    cur = load_settings()
    for k, v in new.items():
        if k not in DEFAULT_SETTINGS:
            continue
        if k == "voice" and v not in VOICES:
            continue
        if k == "quality" and v not in QUALITIES:
            continue
        if k == "original_volume":
            try:
                v = min(1.0, max(0.0, float(v)))
            except (TypeError, ValueError):
                continue
        if k in ("use_gpu", "remove_voice"):
            v = bool(v)
        if k == "cpu_share" and v not in ("moitie", "max"):
            continue
        cur[k] = v
    with _settings_lock:
        write_json_atomic(SETTINGS_FILE, cur)
    return cur


def cpu_threads() -> int:
    """Nombre de cœurs utilisés : on laisse toujours de la marge au PC."""
    n = os.cpu_count() or 4
    if load_settings().get("cpu_share") == "max":
        return max(1, n - 1)
    return max(1, min(8, n // 2))


def whisper_model_dir(quality: str) -> Path:
    return MODELS_DIR / f"whisper-{QUALITIES.get(quality, QUALITIES['equilibre'])['model']}"


def installed_qualities() -> list[str]:
    return [q for q in QUALITIES if (whisper_model_dir(q) / "model.bin").exists()]


def write_json_atomic(path: Path, data) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(data, ensure_ascii=False, indent=1), encoding="utf-8")
    os.replace(tmp, path)


def read_json(path: Path, default=None):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return default
