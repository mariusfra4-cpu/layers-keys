Unicode true
!include "MUI2.nsh"
Name "MOV en MP4"
OutFile "dist\MOV-en-MP4-Installation.exe"
; Installation pour l'utilisateur seul : aucun mot de passe administrateur demandé.
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\MOV en MP4"
SetCompressor /SOLID lzma
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\MOVenMP4"
!define MUI_ICON "app.ico"
!define MUI_UNICON "app.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\MOV en MP4.exe"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "French"
Section
  SetOutPath "$INSTDIR"
  File "dist\MOV en MP4.exe"
  File "dist\ffmpeg.exe"
  File "dist\FFmpeg-LICENCE.txt"
  File "app.ico"
  CreateShortcut "$DESKTOP\MOV en MP4.lnk" "$INSTDIR\MOV en MP4.exe" "" "$INSTDIR\app.ico"
  CreateShortcut "$SMPROGRAMS\MOV en MP4.lnk" "$INSTDIR\MOV en MP4.exe" "" "$INSTDIR\app.ico"
  WriteUninstaller "$INSTDIR\Desinstaller.exe"
  WriteRegStr HKCU "${UNKEY}" "DisplayName" "MOV en MP4"
  WriteRegStr HKCU "${UNKEY}" "DisplayIcon" "$INSTDIR\app.ico"
  WriteRegStr HKCU "${UNKEY}" "UninstallString" '"$INSTDIR\Desinstaller.exe"'
SectionEnd
Section "Uninstall"
  Delete "$INSTDIR\MOV en MP4.exe"
  Delete "$INSTDIR\ffmpeg.exe"
  Delete "$INSTDIR\FFmpeg-LICENCE.txt"
  Delete "$INSTDIR\app.ico"
  Delete "$INSTDIR\Desinstaller.exe"
  RMDir "$INSTDIR"
  Delete "$DESKTOP\MOV en MP4.lnk"
  Delete "$SMPROGRAMS\MOV en MP4.lnk"
  RMDir /r "$LOCALAPPDATA\MOV en MP4\fenetre"
  RMDir "$LOCALAPPDATA\MOV en MP4"
  DeleteRegKey HKCU "${UNKEY}"
SectionEnd
