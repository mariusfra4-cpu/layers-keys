#!/bin/bash
# Édition perso (seulement pour JB Praise, dépôt privé) : ajoute la librairie personnelle (branche « perso-sons »)
# aux pads livrés. Usage : perso_merge.sh <dossier payload>
set -eo pipefail
OUT="$1"
T="$(mktemp -d)"
git fetch -q --depth 1 origin perso-sons
git archive FETCH_HEAD | tar -x -C "$T"
test -d "$T/Pads"
# ordre : la librairie perso d'abord, puis les pads Spacepad
ORD="$(cat "$T/Pads/ordre.txt" "$OUT/Spacepad Pads/ordre.txt" 2>/dev/null)"
mkdir -p "$OUT/Spacepad Pads" "$OUT/Spacepad Crowds"
cp -R "$T/Pads/." "$OUT/Spacepad Pads/"
[ -d "$T/Crowds" ] && cp -R "$T/Crowds/." "$OUT/Spacepad Crowds/"
printf '%s\n' "$ORD" > "$OUT/Spacepad Pads/ordre.txt"
echo "pads : $(find "$OUT/Spacepad Pads" -name '*.ogg' | wc -l | tr -d ' ') sons, crowds : $(find "$OUT/Spacepad Crowds" -name '*.ogg' | wc -l | tr -d ' ') sons"
rm -rf "$T"
