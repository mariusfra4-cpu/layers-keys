"""Appels à ffmpeg : extraction du son, encodage, assemblage de la vidéo doublée."""
from __future__ import annotations

import logging
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

log = logging.getLogger(__name__)

IS_WINDOWS = sys.platform == "win32"
# Sous Windows : pas de fenêtre noire et priorité basse pour ne pas ralentir le PC.
_CREATIONFLAGS = (0x08000000 | 0x00004000) if IS_WINDOWS else 0  # CREATE_NO_WINDOW | BELOW_NORMAL


_running: set = set()


def kill_all() -> None:
    """Arrête les ffmpeg en cours (à la fermeture du logiciel)."""
    for proc in list(_running):
        try:
            proc.kill()
        except OSError:
            pass


class Cancelled(Exception):
    pass


class MediaError(Exception):
    pass


def ffmpeg_exe() -> str:
    try:
        import imageio_ffmpeg

        return imageio_ffmpeg.get_ffmpeg_exe()
    except Exception:  # noqa: BLE001 - repli sur le ffmpeg du système
        exe = shutil.which("ffmpeg")
        if not exe:
            raise MediaError("ffmpeg est introuvable. Relance l'installation.")
        return exe


def _popen(args: list[str]) -> subprocess.Popen:
    kwargs = dict(stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    if IS_WINDOWS:
        kwargs["creationflags"] = _CREATIONFLAGS
    else:
        kwargs["preexec_fn"] = lambda: os.nice(10)
    return subprocess.Popen(args, **kwargs)


def run_ffmpeg(args: list[str], cancel=None, duration: float | None = None, on_progress=None) -> None:
    """Lance ffmpeg ; lit la progression ; s'arrête proprement si `cancel()` devient vrai."""
    cmd = [ffmpeg_exe(), "-hide_banner", "-nostdin", "-y", *args]
    log.info("ffmpeg %s", " ".join(args))
    proc = _popen(cmd)
    _running.add(proc)
    tail: list[str] = []
    buf = b""
    time_re = re.compile(rb"time=(\d+):(\d+):(\d+(?:\.\d+)?)")
    try:
        while True:
            chunk = proc.stderr.read1(4096) if hasattr(proc.stderr, "read1") else proc.stderr.read(4096)
            if not chunk:
                break
            buf += chunk
            parts = re.split(rb"[\r\n]", buf)
            buf = parts.pop()
            for line in parts:
                if line:
                    tail.append(line.decode("utf-8", "replace"))
                    del tail[:-30]
                m = time_re.search(line)
                if m and duration and on_progress:
                    t = int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3))
                    on_progress(min(1.0, t / duration))
            if cancel and cancel():
                proc.kill()
                raise Cancelled()
        proc.wait()
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        _running.discard(proc)
    if proc.returncode != 0:
        msg = "\n".join(tail[-6:])
        raise MediaError(f"ffmpeg a échoué : {msg}")


def probe(path: Path) -> dict:
    """Durée et codecs, lus dans la sortie de `ffmpeg -i`."""
    proc = subprocess.run(
        [ffmpeg_exe(), "-hide_banner", "-i", str(path)],
        stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        creationflags=_CREATIONFLAGS if IS_WINDOWS else 0,
    )
    text = proc.stderr.decode("utf-8", "replace")
    info = {"duration": 0.0, "video": None, "audio": None, "channels": "stereo"}
    m = re.search(r"Duration:\s*(\d+):(\d+):(\d+(?:\.\d+)?)", text)
    if m:
        info["duration"] = int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3))
    for line in text.splitlines():
        if "Stream #" in line and "Video:" in line and info["video"] is None:
            if "attached pic" not in line:
                info["video"] = line.split("Video:")[1].strip().split()[0].strip(",")
        if "Stream #" in line and "Audio:" in line and info["audio"] is None:
            info["audio"] = line.split("Audio:")[1].strip().split()[0].strip(",")
            info["channels"] = "mono" if ", mono," in line else "stereo"
    if not info["audio"] and not info["video"]:
        raise MediaError("Ce fichier est illisible ou abîmé : ce n'est peut-être pas une vraie vidéo.")
    if not info["audio"]:
        raise MediaError("Ce fichier ne contient pas de son.")
    return info


BROWSER_VIDEO = {"h264", "vp8", "vp9", "av1"}
BROWSER_AUDIO = {"aac", "mp3", "opus", "vorbis"}
BROWSER_CONTAINERS = {".mp4", ".m4v", ".webm", ".mov", ".mp3", ".m4a", ".ogg", ".wav", ".opus"}
