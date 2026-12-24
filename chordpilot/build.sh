#!/bin/sh
# Construit JB ChordPilot et son installateur Windows (depuis Linux : Go + nsis).
set -e
cd "$(dirname "$0")"
GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w -H=windowsgui" -o nsis/JBChordPilot.exe .
cd nsis && makensis -V2 setup.nsi && ls -l *.exe
