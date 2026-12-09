#!/usr/bin/env bash
# Fabrique la version hors ligne de Transcours pour Windows (Python portable + composants + modèles).
# Usage : tools/construire_hors_ligne.sh <dossier_de_sortie>
# Nécessite internet (nuget.org, PyPI, huggingface.co) et Python 3 avec pip.
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:?dossier de sortie}"
APP="$OUT/transcours"
rm -rf "$APP" && mkdir -p "$APP/python" "$OUT/_tmp"
curl -sSL -o "$OUT/_tmp/python.nupkg" https://api.nuget.org/v3-flatcontainer/python/3.12.8/python.3.12.8.nupkg
python3 - "$OUT/_tmp/python.nupkg" "$APP/python" <<'PY'
import os, sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
for n in z.namelist():
    if n.startswith("tools/") and not n.endswith("/"):
        out = os.path.join(sys.argv[2], n[6:]); os.makedirs(os.path.dirname(out), exist_ok=True)
        open(out, "wb").write(z.read(n))
PY
python3 -m pip wheel -q --no-deps proxy_tools -w "$OUT/_tmp/wheels"
WIN=(--platform win_amd64 --python-version 3.12 --implementation cp --abi cp312 --only-binary=:all:)
python3 -m pip install -q --target "$APP/python/Lib/site-packages" "${WIN[@]}" --find-links "$OUT/_tmp/wheels" \
  -r "$SRC/requirements.txt" pythonnet colorama
python3 -m pip download -q msvc-runtime "${WIN[@]}" --no-deps -d "$OUT/_tmp/msvc"
python3 - "$OUT/_tmp/msvc" "$APP/python" <<'PY'
import glob, os, sys, zipfile
z = zipfile.ZipFile(glob.glob(sys.argv[1] + "/*.whl")[0])
for n in z.namelist():
    if "/data/" in n and "/Scripts/" not in n and n.endswith(".dll"):
        open(os.path.join(sys.argv[2], os.path.basename(n)), "wb").write(z.read(n))
PY
(cd "$SRC" && tar --exclude=__pycache__ --exclude=.pytest_cache --exclude=tests --exclude=tools --exclude=.venv \
  --exclude=modeles --exclude=donnees -cf - .) | (cd "$APP" && tar -xf -)
python3 -m pip install -q --target "$OUT/_tmp/hf" huggingface_hub
PYTHONPATH="$OUT/_tmp/hf" TRANSCOURS_MODELS="$APP/modeles" python3 "$SRC/setup_models.py" --qualite rapide equilibre
rm -rf "$OUT/_tmp" "$APP"/modeles/*/.cache
echo "Version hors ligne prête dans $APP"
