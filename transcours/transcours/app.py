"""Point d'entrée : lance le serveur local, la file d'attente et la fenêtre Transcours."""
from __future__ import annotations

import logging
import os
import subprocess
import sys
import threading
import urllib.request

from . import config, media

log = logging.getLogger("transcours")


def _lower_priority() -> None:
    """Priorité « inférieure à la normale » : Windows donne toujours la main à tes autres logiciels."""
    try:
        import psutil

        p = psutil.Process()
        if sys.platform == "win32":
            p.nice(psutil.BELOW_NORMAL_PRIORITY_CLASS)
        else:
            p.nice(10)
    except Exception as e:  # noqa: BLE001
        log.warning("Priorité non modifiée : %s", e)


def _already_running(url: str) -> bool:
    try:
        with urllib.request.urlopen(url + "/api/ping", timeout=1) as r:
            return b"Transcours" in r.read()
    except OSError:
        return False


def _message(text: str) -> None:
    if sys.platform == "win32":
        import ctypes

        ctypes.windll.user32.MessageBoxW(None, text, config.APP_NAME, 0x40)
    else:
        print(text)


def _open_path(path: str) -> None:
    if sys.platform == "win32":
        os.startfile(path)  # noqa: S606
    else:
        subprocess.Popen(["xdg-open", path])


def main() -> None:
    config.setup_logging()
    url = f"http://127.0.0.1:{config.PORT}"
    if _already_running(url):
        _message("Transcours est déjà ouvert.")
        return
    _lower_priority()

    from werkzeug.serving import make_server

    from .library import Library
    from .server import create_app

    lib = Library()
    holder: dict = {}

    def pick_files():
        import webview

        w = holder.get("window")
        if not w:
            return []
        exts = ";".join(f"*{e}" for e in sorted(config.MEDIA_EXTS))
        res = w.create_file_dialog(webview.FileDialog.OPEN, allow_multiple=True,
                                   file_types=(f"Vidéos et sons ({exts})", "Tous les fichiers (*.*)"))
        return list(res or [])

    def pick_folder():
        import webview

        w = holder.get("window")
        if not w:
            return []
        res = w.create_file_dialog(webview.FileDialog.FOLDER)
        return list(res or [])

    try:
        import webview  # noqa: F401
        has_webview = True
    except Exception as e:  # noqa: BLE001
        log.warning("Fenêtre intégrée indisponible (%s) : ouverture dans le navigateur.", e)
        has_webview = False

    app = create_app(lib, pick_files, pick_folder, _open_path,
                     native_available=lambda: holder.get("window") is not None)
    server = make_server("127.0.0.1", config.PORT, app, threaded=True)
    threading.Thread(target=server.serve_forever, name="server", daemon=True).start()
    lib.start()
    log.info("Transcours démarré sur %s", url)

    def shutdown():
        log.info("Fermeture de Transcours")
        media.kill_all()
        server.shutdown()

    if has_webview:
        import webview

        webview.settings["ALLOW_DOWNLOADS"] = True
        window = webview.create_window(
            config.APP_NAME, url, width=1360, height=880, min_size=(960, 640),
            background_color="#0E0F13", text_select=True,
        )
        holder["window"] = window

        def on_loaded():
            # Glisser-déposer de fichiers ou de dossiers depuis l'Explorateur Windows.
            try:
                from webview.dom import DOMEventHandler

                def on_drop(e):
                    files = (e.get("dataTransfer") or {}).get("files") or []
                    paths = [f.get("pywebviewFullPath") for f in files if f.get("pywebviewFullPath")]
                    if paths:
                        lib.add_paths(paths)

                window.dom.document.events.drop += DOMEventHandler(on_drop, True, True)
            except Exception as e:  # noqa: BLE001
                log.warning("Glisser-déposer indisponible : %s", e)

        window.events.loaded += on_loaded
        try:
            webview.start(private_mode=False)
            shutdown()
            os._exit(0)
        except Exception as e:  # noqa: BLE001 - ex. composant WebView2 absent : on passe au navigateur
            log.error("Fenêtre intégrée impossible (%s) : ouverture dans le navigateur.", e)
            holder["window"] = None
    _browser_mode(url, shutdown)


def _browser_mode(url: str, shutdown) -> None:
    import webbrowser

    webbrowser.open(url)
    try:
        threading.Event().wait()
    except KeyboardInterrupt:
        shutdown()


if __name__ == "__main__":
    main()
