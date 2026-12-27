#!/bin/bash
# Installe l'application dans l'émulateur, lance les essais et récupère les captures.
cd "$(dirname "$0")"
O=app/build/outputs/apk
adb install -r $O/debug/app-debug.apk && adb install -r $O/androidTest/debug/app-debug-androidTest.apk || exit 1
timeout 300 adb shell am instrument -w com.jbpraise.movmp4.test/androidx.test.runner.AndroidJUnitRunner | tee /tmp/res.txt
adb pull /sdcard/Android/data/com.jbpraise.movmp4/files ../captures
# Une petite capture dans le journal (le stockage des fichiers Actions peut être plein).
convert ../captures/iphone-hdr.mov.png -resize 480x -quality 70 /tmp/c.jpg && echo "CAPTURE $(base64 -w0 /tmp/c.jpg)"
adb logcat -d -s movmp4 AndroidRuntime:E | tail -60
grep -q "^OK (4 tests)" /tmp/res.txt
