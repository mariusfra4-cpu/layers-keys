"""Télécharge une seule fois les modèles d'IA. Ensuite Transcours fonctionne sans internet.

Utilisation : python setup_models.py [--qualite rapide|equilibre|precis ...]
"""
from __future__ import annotations

import argparse
import hashlib
import shutil
import urllib.request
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

# Retrait de la voix : modèle MDX-Net « Kim_Vocal_2 » du projet Ultimate Vocal Remover (licence MIT).
SEPARATION_URL = "https://github.com/TRvlvr/model_repo/releases/download/all_public_uvr_models/Kim_Vocal_2.onnx"
SEPARATION_SHA256 = "ce74ef3b6a6024ce44211a07be9cf8bc6d87728cc852a68ab34eb8e58cde9c8b"


def download_separation(dest: Path) -> None:
    tmp = dest.with_suffix(".part")
    urllib.request.urlretrieve(SEPARATION_URL, tmp)
    digest = hashlib.sha256(tmp.read_bytes()).hexdigest()
    if digest != SEPARATION_SHA256:
        tmp.unlink(missing_ok=True)
        raise RuntimeError("fichier abîmé (empreinte différente)")
    tmp.replace(dest)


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
        print(f"[1/4] Reconnaissance vocale ({name})…")
        retry(lambda: snapshot_download(WHISPER_REPOS[name], local_dir=str(dest)), "la reconnaissance vocale")

    dest = config.MODELS_DIR / "nllb"
    if (dest / "model.bin").exists():
        print("[ok] Traducteur déjà installé")
    else:
        print("[2/4] Traducteur (environ 600 Mo)…")
        retry(lambda: snapshot_download(NLLB_REPO, local_dir=str(dest),
                                        allow_patterns=["*.bin", "*.model", "*.txt", "*.json"]), "le traducteur")

    vdir = config.MODELS_DIR / "voix"
    vdir.mkdir(parents=True, exist_ok=True)
    print("[3/4] Voix françaises…")
    for name, rel in VOICE_PATHS.items():
        for ext in (".onnx", ".onnx.json"):
            target = vdir / f"{name}{ext}"
            if target.exists():
                continue
            p = retry(lambda: hf_hub_download(VOICE_REPO, rel + ext, local_dir=str(vdir / "_hf")), f"la voix {name}")
            shutil.move(p, target)
    shutil.rmtree(vdir / "_hf", ignore_errors=True)

    sdir = config.MODELS_DIR / "separation"
    sdir.mkdir(parents=True, exist_ok=True)
    target = sdir / "Kim_Vocal_2.onnx"
    if target.exists():
        print("[ok] Retrait de la voix d'origine déjà installé")
    else:
        print("[4/4] Retrait de la voix d'origine (environ 65 Mo)…")
        retry(lambda: download_separation(target), "le modèle de retrait de la voix")
    print("Tous les modèles sont installés. Transcours peut maintenant fonctionner hors ligne.")


if __name__ == "__main__":
    main()
