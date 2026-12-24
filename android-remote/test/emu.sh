#!/bin/bash
# Essai de la télécommande dans l'émulateur : installation, démarrage, captures de l'écran principal et des réglages,
# appui sur M de la piste 1, glissement d'un fader, vérification que l'application ne plante pas.
APK=$1
OUT=$2
mkdir -p "$OUT"
log() { echo "$@" | tee -a "$OUT/03_emulateur.txt"; }
adb wait-for-device
adb shell settings put system accelerometer_rotation 0
adb install -r "$APK" 2>&1 | tee -a "$OUT/03_emulateur.txt"
adb shell am start -W -n com.jbpraise.layersremote/.MainActivity 2>&1 | tee -a "$OUT/03_emulateur.txt"
sleep 6
shot() { adb exec-out screencap -p > "$OUT/$1.png"; log "capture $1"; }
# taille de l'écran (l'application est en paysage) et densité : mêmes calculs que RemoteView.java
read W H < <(adb shell wm size | sed -E 's/.* ([0-9]+)x([0-9]+).*/\1 \2/')
if [ "$W" -lt "$H" ]; then t=$W; W=$H; H=$t; fi
DEN=$(adb shell wm density | sed -E 's/.* ([0-9]+).*/\1/' | tail -1)
dp() { echo $(( $1 * DEN / 160 )); }
log "écran : ${W}x${H}, densité $DEN"
TOP=$(( H * 13 / 100 )); [ $TOP -lt $(dp 56) ] && TOP=$(dp 56)
PW_=$(( W * 19 / 100 )); PX=$(( W - $(dp 8) - PW_ ))
SW=$(( (PX - $(dp 8) - $(dp 5)) / 9 ))
BTOP=$(( TOP + $(dp 36) )); BH=$(( H / 10 )); [ $BH -lt $(dp 40) ] && BH=$(dp 40)
FTOP=$(( BTOP + BH + $(dp 12) )); FBOT=$(( H - $(dp 34) ))
PRW=$(( (W * 595 / 1000 - 7 * $(dp 5)) / 8 ))
preset() { echo $(( W * 155 / 1000 + $1 * (PRW + $(dp 5)) + PRW / 2 )); }
LIVEY=$(( TOP + $(dp 36) )); LIVEH=$(( (H - TOP) * 26 / 100 ))
SETH=$(( (H - TOP) * 13 / 100 )); [ $SETH -lt $(dp 38) ] && SETH=$(dp 38)
SETY=$(( H - $(dp 20) - SETH ))
PCX=$(( PX + PW_ / 2 ))
shot 1_ecran
# renommer la piste 1 : toucher son nom, taper « Louange », OK
SX0=$(dp 5)
adb shell input tap $(( SX0 + $(dp 40) )) $(( TOP + $(dp 22) ))
sleep 2
shot 1b_renommer
adb shell input text Louange
sleep 1
adb shell uiautomator dump /sdcard/u.xml >/dev/null 2>&1
OKB=$(adb shell cat /sdcard/u.xml | tr '>' '\n' | grep -E 'text="OK"' | sed -E 's/.*bounds="\[([0-9]+),([0-9]+)\]\[([0-9]+),([0-9]+)\]".*/\1 \2 \3 \4/' | head -1)
if [ -n "$OKB" ]; then set -- $OKB; adb shell input tap $(( ($1 + $3) / 2 )) $(( ($2 + $4) / 2 )); log "renommage : OK touché"; else log "renommage : bouton OK introuvable"; adb shell input keyevent 4; fi
sleep 2
shot 1c_renomme
# M de la piste 1 (premier tiers des boutons de la bande 1)
SX=$(dp 5); BW=$(( (SW - $(dp 6) - $(dp 16)) / 3 ))
adb shell input tap $(( SX + $(dp 4) + BW / 2 )) $(( BTOP + BH / 2 ))
sleep 1
# fader de la piste 2 : on le descend franchement (glisser vers le bas)
FX=$(( SX + SW + (SW - $(dp 6)) / 2 ))
adb shell input swipe $FX $(( (FTOP + FBOT) / 2 )) $FX $(( FBOT - $(dp 4) )) 500
sleep 1
# preset 3
adb shell input tap $(preset 2) $(( TOP / 2 ))
sleep 1
shot 2_apres_gestes
# sustain tenu pendant la capture : appui long en arrière-plan
adb shell input swipe $PCX $(( LIVEY + LIVEH / 2 )) $PCX $(( LIVEY + LIVEH / 2 )) 3000 &
sleep 1.5
shot 3_sustain
wait
adb shell input tap $PCX $(( SETY + SETH / 2 ))
sleep 1
shot 5_reglages
adb shell input tap $PCX $(( SETY + SETH / 2 ))
sleep 1
shot 6_retour
if adb shell pidof com.jbpraise.layersremote >/dev/null; then
  log "application en marche : OK"
else
  log "application arrêtée : PLANTAGE"
  adb logcat -d | grep -iE 'AndroidRuntime|FATAL|layersremote' | tail -60 >> "$OUT/03_emulateur.txt"
  exit 1
fi
adb logcat -d | grep -iE 'AndroidRuntime|FATAL' | tail -20 >> "$OUT/03_emulateur.txt"
exit 0
