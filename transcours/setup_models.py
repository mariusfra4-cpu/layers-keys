"""Télécharge une seule fois les modèles d'IA. Ensuite Transcours fonctionne sans internet.

Utilisation : python setup_models.py [--qualite rapide|equilibre|precis ...]
"""
from __future__ import annotations

import argparse
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from transcours import config  # noqa: E402

WHISPER_REPOS = {"base": "Systran/faster-whisper-base", "small": "Systran/faster-whisper-small",
                 "medium": "Systran/faster-whisper-medium"}
NLLB_REPO = "JustFrederik/nllb-200-distilled-600M-ct2-int8"
VOICE_REPO = "rhasspy/piper-voices"
VOICE_PATHS = {
    "fr_FR-tom-medium": "fr/fr_FR/tom/medium/fr_FR-tom-medium",
    "fr_FR-siwis-medium": "fr/fr_FR/siwis/medium/fr_FR-siwis-medium",
}


def retry(fn, what: str):
    for attempt in range(1, 5):
        try:
            return fn()
        except Exception as e:  # noqa: BLE001
            print(f"  Problème pendant le téléchargement de {what} ({e}). Nouvel essai {attempt}/4…")
            time.sleep(3 * attempt)
    raise SystemExit(f"Échec du téléchargement de {what}. Vérifie ta connexion internet et relance l'installation.")


def main():
    from huggingface_hub import hf_hub_download, snapshot_download

    ap = argparse.ArgumentParser()
    ap.add_argument("--qualite", nargs="*", default=["equilibre"], choices=list(config.QUALITIES))
    args = ap.parse_args()
    config.MODELS_DIR.mkdir(parents=True, exist_ok=True)

    for q in args.qualite:
        name = config.QUALITIES[q]["model"]
        dest = config.whisper_model_dir(q)
        if (dest / "model.bin").exists():
            print(f"[ok] Reconnaissance vocale ({name}) déjà installée")
            continue
        print(f"[1/3] Reconnaissance vocale ({name})…")
        retry(lambda: snapshot_download(WHISPER_REPOS[name], local_dir=str(dest)), "la reconnaissance vocale")

    dest = config.MODELS_DIR / "nllb"
    if (dest / "model.bin").exists():
        print("[ok] Traducteur déjà installé")
    else:
        print("[2/3] Traducteur (environ 600 Mo)…")
        retry(lambda: snapshot_download(NLLB_REPO, local_dir=str(dest),
                                        allow_patterns=["*.bin", "*.model", "*.txt", "*.json"]), "le traducteur")

    vdir = config.MODELS_DIR / "voix"
    vdir.mkdir(parents=True, exist_ok=True)
    print("[3/3] Voix françaises…")
    for name, rel in VOICE_PATHS.items():
        for ext in (".onnx", ".onnx.json"):
            target = vdir / f"{name}{ext}"
            if target.exists():
                continue
            p = retry(lambda: hf_hub_download(VOICE_REPO, rel + ext, local_dir=str(vdir / "_hf")), f"la voix {name}")
            shutil.move(p, target)
    shutil.rmtree(vdir / "_hf", ignore_errors=True)
    print("Tous les modèles sont installés. Transcours peut maintenant fonctionner hors ligne.")


if __name__ == "__main__":
    main()
