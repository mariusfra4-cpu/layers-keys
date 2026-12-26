"""Bibliothèque des cours et file d'attente : un seul cours traité à la fois, en arrière-plan."""
from __future__ import annotations

import hashlib
import logging
import shutil
import threading
import time
import traceback
from pathlib import Path

from . import config, pipeline
from .media import Cancelled, MediaError

log = logging.getLogger(__name__)

STAGES = ["preparation", "isolation", "transcription", "traduction", "voix", "fond", "sous-titres"]


def item_id(path: Path) -> str:
    return hashlib.sha1(str(path.resolve()).lower().encode("utf-8")).hexdigest()[:16]


class Library:
    def __init__(self):
        self.lock = threading.RLock()
        self.wake = threading.Event()
        self.paused = False
        self.current: str | None = None
        self._cancel_current = False
        raw = config.read_json(config.LIBRARY_FILE, {}) or {}
        self.items: dict[str, dict] = raw.get("items", {})
        self.paused = bool(raw.get("paused", False))
        for it in self.items.values():  # un traitement interrompu reprend au démarrage
            if it.get("status") == "processing":
                it["status"] = "queued"
            if it.get("export", {}).get("status") == "running":
                it["export"] = {"status": "queued"}
        self._upgrade_old_courses()
        self._save()
        self.thread = threading.Thread(target=self._run, name="worker", daemon=True)

    def _upgrade_old_courses(self):
        """Cours doublés avant la version 1.1 : on leur ajoute le fond sans la voix de l'intervenant.
        Le reste (transcription, traduction, voix française) est déjà sur le disque et n'est pas refait."""
        from . import separation

        if not (config.load_settings().get("remove_voice", True) and separation.available()):
            return
        for it in self.items.values():
            if it.get("status") == "done" and it.get("voice_file") and not it.get("fond_file") \
                    and not it.get("fond_failed"):
                it["status"] = "queued"
                it["stage"] = "fond"

    # ------------------------------------------------------------ stockage
    def _save(self):
        with self.lock:
            config.write_json_atomic(config.LIBRARY_FILE, {"items": self.items, "paused": self.paused})

    def work_dir(self, iid: str) -> Path:
        d = config.WORK_DIR / iid
        d.mkdir(parents=True, exist_ok=True)
        return d

    def snapshot(self) -> dict:
        with self.lock:
            items = sorted(self.items.values(), key=lambda x: (x.get("group", ""), x.get("title", "").lower()))
            return {"items": [dict(i) for i in items], "paused": self.paused, "current": self.current}

    # ------------------------------------------------------------ actions
    def add_paths(self, paths: list[str]) -> int:
        found: list[Path] = []
        for p in paths:
            path = Path(p)
            if path.is_dir():
                for f in sorted(path.rglob("*")):
                    if f.is_file() and f.suffix.lower() in config.MEDIA_EXTS and "Transcours (français)" not in f.parts:
                        found.append(f)
            elif path.is_file() and path.suffix.lower() in config.MEDIA_EXTS:
                found.append(path)
        added = 0
        with self.lock:
            for f in found:
                iid = item_id(f)
                if iid in self.items:
                    continue
                self.items[iid] = {
                    "id": iid, "path": str(f.resolve()), "title": f.stem, "group": f.parent.name,
                    "status": "queued", "stage": None, "progress": 0.0, "error": None,
                    "voice": config.load_settings()["voice"], "added": time.time(),
                }
                added += 1
            self._save()
        self.wake.set()
        return added

    def remove(self, iid: str):
        with self.lock:
            if iid not in self.items:
                return
            if self.current == iid:
                self._cancel_current = True
            self.items.pop(iid)
            self._save()
        # On n'efface jamais la vidéo d'origine : seulement les fichiers produits par Transcours.
        shutil.rmtree(config.WORK_DIR / iid, ignore_errors=True)

    def retry(self, iid: str):
        with self.lock:
            it = self.items.get(iid)
            if it and it["status"] == "error":
                it.update(status="queued", error=None, progress=0.0)
                self._save()
        self.wake.set()

    def set_paused(self, paused: bool):
        with self.lock:
            self.paused = paused
            if paused and self.current:
                self._cancel_current = True
            self._save()
        self.wake.set()

    def change_voice(self, iid: str, voice: str):
        if voice not in config.VOICES:
            return
        with self.lock:
            it = self.items.get(iid)
            if not it:
                return
            it["voice"] = voice
            if it["status"] == "done":
                it["status"] = "queued"
                it["stage"] = "voix"
            self._save()
        self.wake.set()

    def request_export(self, iid: str):
        with self.lock:
            it = self.items.get(iid)
            if it and it["status"] == "done":
                it["export"] = {"status": "queued", "progress": 0.0}
                self._save()
        self.wake.set()

    def get(self, iid: str) -> dict | None:
        with self.lock:
            it = self.items.get(iid)
            return dict(it) if it else None

    # ------------------------------------------------------------ travail
    def start(self):
        self.thread.start()

    def _next(self):
        with self.lock:
            if self.paused:
                return None, None
            for it in sorted(self.items.values(), key=lambda x: x["added"]):
                if it.get("export", {}).get("status") == "queued":
                    return it["id"], "export"
            for it in sorted(self.items.values(), key=lambda x: x["added"]):
                if it["status"] == "queued":
                    return it["id"], "process"
        return None, None

    def _cancelled(self) -> bool:
        return self._cancel_current

    def _run(self):
        while True:
            iid, kind = self._next()
            if not iid:
                self.wake.wait(timeout=2.0)
                self.wake.clear()
                continue
            with self.lock:
                self.current = iid
                self._cancel_current = False
            try:
                if kind == "export":
                    self._export(iid)
                else:
                    self._process(iid)
            except Cancelled:
                log.info("Traitement interrompu : %s", iid)
                with self.lock:
                    it = self.items.get(iid)
                    if it:
                        if kind == "export":
                            it["export"] = {"status": "queued"}
                        elif it["status"] == "processing":
                            it["status"] = "queued"
            except Exception as e:  # noqa: BLE001 - une erreur sur un cours ne bloque jamais les autres
                log.error("Erreur sur %s :\n%s", iid, traceback.format_exc())
                msg = str(e) if isinstance(e, (pipeline.PipelineError, MediaError)) else (
                    f"Erreur inattendue : {e}. Détails dans le dossier donnees/journaux.")
                with self.lock:
                    it = self.items.get(iid)
                    if it:
                        if kind == "export":
                            it["export"] = {"status": "error", "error": msg}
                        else:
                            it.update(status="error", error=msg)
            finally:
                with self.lock:
                    self.current = None
                    self._save()

    def _set(self, iid: str, **kw):
        with self.lock:
            it = self.items.get(iid)
            if it is None:
                raise Cancelled()
            it.update(kw)

    def _process(self, iid: str):
        it = self.get(iid)
        src = Path(it["path"])
        if not src.exists():
            raise pipeline.PipelineError("Le fichier d'origine a été déplacé ou supprimé.")
        work = self.work_dir(iid)
        cancel = self._cancelled

        def prog(stage):
            def f(x):
                self._set(iid, stage=stage, progress=round(float(x), 3))
            return f

        self._set(iid, status="processing", stage="preparation", progress=0.0, error=None)
        self._save()
        info = pipeline.prepare(src, work, cancel, prog("preparation"))
        self._set(iid, duration=info["duration"], video_codec=info["video"], preview=info["preview"],
                  channels=info["channels"])

        self._set(iid, stage="isolation", progress=0.0)
        pipeline.isolate(src, work, cancel, prog("isolation"))

        self._set(iid, stage="transcription", progress=0.0)
        tx = pipeline.transcribe(work, info["duration"], cancel, prog("transcription"))
        self._set(iid, lang=tx["lang"], lang_name=tx["lang_name"], sentences=len(tx["sentences"]))
        self._save()
        if not tx["sentences"]:
            raise pipeline.PipelineError("Aucune parole n'a été détectée dans ce fichier.")

        self._set(iid, stage="traduction", progress=0.0)
        tr = pipeline.translate(work, tx, cancel, prog("traduction"))
        self._save()

        if tx["lang"] == "fr":
            voice_file = None  # déjà en français : on garde la voix d'origine
        else:
            self._set(iid, stage="voix", progress=0.0)
            voice_file = pipeline.dub(work, tr, info["duration"], self.get(iid)["voice"], cancel, prog("voix"))

        fond_file = None
        if voice_file and config.load_settings().get("remove_voice", True):
            self._set(iid, stage="fond", progress=0.0)
            try:
                fond_file = pipeline.remove_voice(src, work, tx, info["duration"], info["channels"],
                                                  cancel, prog("fond"))
            except (Cancelled, pipeline.PipelineError):
                raise
            except Exception:  # noqa: BLE001 - le cours reste utilisable, sa voix est seulement baissée
                log.error("Retrait de la voix impossible pour %s :\n%s", iid, traceback.format_exc())
                self._set(iid, fond_failed=True)

        self._set(iid, stage="sous-titres", progress=0.5)
        pipeline.subtitles(work, tr)
        pipeline.cleanup_temp(work)  # libère de la place
        self._set(iid, status="done", stage=None, progress=1.0, voice_file=voice_file,
                  fond_file=fond_file, done_at=time.time())
        self._save()

    def _export(self, iid: str):
        it = self.get(iid)
        src = Path(it["path"])
        if not src.exists():
            raise pipeline.PipelineError("Le fichier d'origine a été déplacé ou supprimé.")

        def prog(x):
            self._set(iid, export={"status": "running", "progress": round(float(x), 3)})

        prog(0.0)
        if "channels" not in it:  # cours traités avant cette version
            from .media import probe
            it["channels"] = probe(src)["channels"]
            self._set(iid, channels=it["channels"])
        out = pipeline.export(src, self.work_dir(iid), it, self._cancelled, prog)
        self._set(iid, export={"status": "done", "path": str(out)})
