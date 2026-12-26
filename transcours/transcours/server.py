"""Petit serveur local (127.0.0.1 uniquement) qui sert l'interface et les fichiers des cours."""
from __future__ import annotations

import logging
from pathlib import Path

from flask import Flask, abort, jsonify, request, send_file, send_from_directory

from . import config
from .library import Library

log = logging.getLogger(__name__)

WORK_FILES = {
    "francais.vtt", "original.vtt", "francais.srt", "original.srt", "transcription_fr.txt",
    "apercu.mp4", "voix_homme.m4a", "voix_femme.m4a", "fond.m4a",
}


def create_app(lib: Library, pick_files=None, pick_folder=None, open_path=None, native_available=lambda: False) -> Flask:
    app = Flask(__name__, static_folder=None)
    app.json.ensure_ascii = False

    @app.after_request
    def no_cache(resp):
        if request.path.startswith("/api/"):
            resp.headers["Cache-Control"] = "no-store"
        return resp

    @app.get("/")
    def index():
        return send_from_directory(config.WEB_DIR, "index.html")

    @app.get("/web/<path:name>")
    def web(name):
        return send_from_directory(config.WEB_DIR, name)

    @app.get("/api/ping")
    def ping():
        return jsonify(app=config.APP_NAME)

    @app.get("/api/state")
    def state():
        snap = lib.snapshot()
        snap["settings"] = config.load_settings()
        snap["qualities"] = [{"id": k, "label": v["label"], "installed": k in config.installed_qualities()}
                             for k, v in config.QUALITIES.items()]
        snap["voices"] = [{"id": k, "label": v["label"]} for k, v in config.VOICES.items()]
        snap["native_dialogs"] = bool(native_available())
        return jsonify(snap)

    @app.post("/api/add")
    def add():
        body = request.get_json(silent=True) or {}
        paths = body.get("paths") or []
        mode = body.get("pick")
        if mode and not native_available():
            paths = []
        elif mode == "files" and pick_files:
            paths = pick_files() or []
        elif mode == "folder" and pick_folder:
            paths = pick_folder() or []
        paths = [p for p in paths if isinstance(p, str) and p.strip()]
        missing = [p for p in paths if not Path(p.strip().strip('"')).exists()]
        n = lib.add_paths([p.strip().strip('"') for p in paths])
        return jsonify(added=n, missing=missing)

    @app.post("/api/item/<iid>/<action>")
    def item_action(iid, action):
        body = request.get_json(silent=True) or {}
        if action == "remove":
            lib.remove(iid)
        elif action == "retry":
            lib.retry(iid)
        elif action == "voice":
            lib.change_voice(iid, body.get("voice", ""))
        elif action == "export":
            lib.request_export(iid)
        elif action == "open-export":
            it = lib.get(iid)
            path = (it or {}).get("export", {}).get("path")
            if path and open_path:
                open_path(str(Path(path).parent))
        else:
            abort(404)
        return jsonify(ok=True)

    @app.post("/api/pause")
    def pause():
        lib.set_paused(bool((request.get_json(silent=True) or {}).get("paused")))
        return jsonify(ok=True)

    @app.post("/api/settings")
    def settings():
        return jsonify(config.save_settings(request.get_json(silent=True) or {}))

    @app.get("/api/item/<iid>/transcript")
    def transcript(iid):
        if not lib.get(iid):
            abort(404)
        data = config.read_json(config.WORK_DIR / iid / "traduction.json", {"sentences": []})
        it = lib.get(iid) or {}
        speech = None
        if it.get("voice_file"):
            vj = config.read_json(config.WORK_DIR / iid / it["voice_file"].replace(".m4a", ".json"), {})
            speech = vj.get("speech")
        if speech is None:  # cours doublés avant cette version : on se base sur les phrases
            from .pipeline import merge_intervals
            speech = merge_intervals([[s["start"], s["end"] + 0.4] for s in data["sentences"] if s.get("fr")])
        data["speech"] = speech
        return jsonify(data)

    @app.get("/api/search")
    def search():
        q = (request.args.get("q") or "").strip().lower()
        if len(q) < 2:
            return jsonify(results=[])
        results = []
        for it in lib.snapshot()["items"]:
            if it["status"] != "done":
                continue
            data = config.read_json(config.WORK_DIR / it["id"] / "traduction.json", {"sentences": []})
            for s in data["sentences"]:
                if q in s.get("fr", "").lower() or q in s.get("text", "").lower():
                    results.append({"id": it["id"], "title": it["title"], "start": s["start"], "fr": s["fr"]})
                    if len(results) >= 50:
                        return jsonify(results=results)
        return jsonify(results=results)

    @app.get("/media/<iid>/source")
    def media_source(iid):
        it = lib.get(iid)
        if not it:
            abort(404)
        if it.get("preview"):
            return send_file(config.WORK_DIR / iid / it["preview"], conditional=True)
        return send_file(it["path"], conditional=True)

    @app.get("/media/<iid>/<name>")
    def media_file(iid, name):
        if name not in WORK_FILES or not lib.get(iid):
            abort(404)
        path = config.WORK_DIR / iid / name
        if not path.exists():
            abort(404)
        as_attachment = name.endswith((".srt", ".txt")) and request.args.get("dl") == "1"
        return send_file(path, conditional=True, as_attachment=as_attachment,
                         download_name=f"{it_title(lib, iid)} - {name}" if as_attachment else None)

    return app


def it_title(lib: Library, iid: str) -> str:
    it = lib.get(iid) or {}
    return it.get("title", "cours")
