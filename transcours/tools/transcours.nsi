; Programme d'installation Windows de Transcours (version hors ligne complète).
; Construction : makensis -DSRC=<dossier transcours prêt> -DOUT=<fichier .exe> tools/transcours.nsi
Unicode true
ManifestDPIAware true
RequestExecutionLevel user
SetCompressor zlib
!include "MUI2.nsh"

!define APP "Transcours"
!define VERSION "1.0.0"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Transcours"

Name "${APP}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\Transcours"
InstallDirRegKey HKCU "Software\Transcours" "Dossier"
BrandingText "Transcours ${VERSION} — fonctionne sans internet"

!define MUI_ICON "${SRC}\assets\transcours.ico"
!define MUI_UNICON "${SRC}\assets\transcours.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Installation de Transcours"
!define MUI_WELCOMEPAGE_TEXT "Transcours traduit tes cours vidéo en français : voix française, sous-titres et transcription, sans internet.$\r$\n$\r$\nTout est inclus dans ce fichier : aucune connexion n'est nécessaire.$\r$\n$\r$\nEspace nécessaire : environ 2,5 Go."
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Ouvrir Transcours maintenant"
!define MUI_FINISHPAGE_RUN_FUNCTION Lancer
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\LISEZMOI.md"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Lire le mode d'emploi"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "French"

Function Lancer
  SetOutPath "$INSTDIR"
  Exec '"$INSTDIR\python\pythonw.exe" "$INSTDIR\lancer.pyw"'
FunctionEnd

Section "Transcours" SecMain
  SectionIn RO
  ; Mise à jour : on remplace le programme, jamais la bibliothèque (dossier donnees).
  RMDir /r "$INSTDIR\python"
  RMDir /r "$INSTDIR\transcours"
  SetOutPath "$INSTDIR"
  File /r "${SRC}\*.*"

  CreateShortCut "$DESKTOP\Transcours.lnk" "$INSTDIR\python\pythonw.exe" '"$INSTDIR\lancer.pyw"' "$INSTDIR\assets\transcours.ico" 0 SW_SHOWNORMAL "" "Traduire et doubler mes cours en français"
  CreateShortCut "$SMPROGRAMS\Transcours.lnk" "$INSTDIR\python\pythonw.exe" '"$INSTDIR\lancer.pyw"' "$INSTDIR\assets\transcours.ico" 0 SW_SHOWNORMAL "" "Traduire et doubler mes cours en français"

  WriteUninstaller "$INSTDIR\Desinstaller.exe"
  WriteRegStr HKCU "Software\Transcours" "Dossier" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "Transcours"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\assets\transcours.ico"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Desinstaller.exe"'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" 2400000
SectionEnd

Section "Uninstall"
  ; Ferme Transcours s'il est ouvert, sans toucher aux autres programmes Python.
  nsExec::Exec 'powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name=''pythonw.exe''\" | Where-Object { $$_.CommandLine -like ''*lancer.pyw*'' } | ForEach-Object { Stop-Process -Id $$_.ProcessId -Force }"'
  Delete "$DESKTOP\Transcours.lnk"
  Delete "$SMPROGRAMS\Transcours.lnk"
  RMDir /r "$INSTDIR\python"
  RMDir /r "$INSTDIR\transcours"
  RMDir /r "$INSTDIR\modeles"
  RMDir /r "$INSTDIR\assets"
  RMDir /r "$INSTDIR\tools"
  Delete "$INSTDIR\*.*"
  MessageBox MB_YESNO|MB_ICONQUESTION "Supprimer aussi ta bibliothèque (voix françaises et sous-titres déjà créés) ?$\r$\nTes vidéos d'origine ne sont jamais supprimées." /SD IDNO IDNO garder
    RMDir /r "$INSTDIR\donnees"
  garder:
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "Software\Transcours"
SectionEnd
