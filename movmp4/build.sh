#!/bin/sh
# Construit dist/MOV-en-MP4-Installation.exe (Go et NSIS requis).
set -e
cd "$(dirname "$0")"
mkdir -p dist
U=https://github.com/eugeneware/ffmpeg-static/releases/download/b6.1.1
[ -f dist/ffmpeg.exe ] || curl -fsSL $U/ffmpeg-win32-x64.gz | gunzip -c > dist/ffmpeg.exe
[ -f dist/FFmpeg-LICENCE.txt ] || curl -fsSL -o dist/FFmpeg-LICENCE.txt $U/win32-x64.LICENSE
GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w -H windowsgui" -o "dist/MOV en MP4.exe" .
makensis -V2 -INPUTCHARSET UTF8 installer.nsi
