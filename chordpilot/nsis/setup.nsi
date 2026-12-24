; Installateur JB ChordPilot - by JB Praise
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!define APP "JB ChordPilot"
!define VER "1.0.0"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\JBChordPilot"
!define CLS "Software\Classes"
Name "${APP}"
OutFile "JB-ChordPilot-Setup-${VER}.exe"
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\JB ChordPilot"
BrandingText "by JB Praise"
SetCompressor /SOLID lzma
VIProductVersion "1.0.0.0"
VIAddVersionKey /LANG=1036 "ProductName" "${APP}"
VIAddVersionKey /LANG=1036 "CompanyName" "JB Praise"
VIAddVersionKey /LANG=1036 "FileDescription" "Installateur de JB ChordPilot"
VIAddVersionKey /LANG=1036 "FileVersion" "${VER}"
VIAddVersionKey /LANG=1036 "LegalCopyright" "© JB Praise"
!define MUI_ICON "chordpilot.ico"
!define MUI_UNICON "chordpilot.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Bienvenue dans JB ChordPilot"
!define MUI_WELCOMEPAGE_TEXT "JB ChordPilot te guide en direct dans tes progressions : le degré que tu joues, l'accord suivant, et le chemin pour y aller.$\r$\n$\r$\nPrépare tes chants, partage-les avec ton groupe, et jouez tous ensemble.$\r$\n$\r$\nby JB Praise"
!define MUI_FINISHPAGE_TITLE "JB ChordPilot est installé"
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Lancer JB ChordPilot"
!define MUI_FINISHPAGE_RUN_FUNCTION Lancer
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "French"

Function Lancer
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\JBChordPilot.exe"'
FunctionEnd
Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "JB ChordPilot demande un Windows 64 bits." /SD IDOK
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd
Function un.onInit
  SetRegView 64
FunctionEnd

Section
  SetShellVarContext all
  nsExec::Exec 'taskkill /IM JBChordPilot.exe'
  Sleep 1200
  nsExec::Exec 'taskkill /F /IM JBChordPilot.exe'
  Sleep 300
  SetOutPath "$INSTDIR"
  File "JBChordPilot.exe"
  File "chordpilot.ico"
  WriteUninstaller "$INSTDIR\Desinstaller.exe"
  CreateShortcut "$SMPROGRAMS\JB ChordPilot.lnk" "$INSTDIR\JBChordPilot.exe" "" "$INSTDIR\chordpilot.ico"
  CreateShortcut "$DESKTOP\JB ChordPilot.lnk" "$INSTDIR\JBChordPilot.exe" "" "$INSTDIR\chordpilot.ico"
  ; double-clic sur un fichier .jbpilot
  WriteRegStr HKLM "${CLS}\.jbpilot" "" "JBChordPilot.Setup"
  WriteRegStr HKLM "${CLS}\JBChordPilot.Setup" "" "Setup JB ChordPilot"
  WriteRegStr HKLM "${CLS}\JBChordPilot.Setup\DefaultIcon" "" "$INSTDIR\chordpilot.ico"
  WriteRegStr HKLM "${CLS}\JBChordPilot.Setup\shell\open\command" "" '"$INSTDIR\JBChordPilot.exe" "%1"'
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "${APP}"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${VER}"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "JB Praise"
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$INSTDIR\chordpilot.ico"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\Desinstaller.exe"'
  WriteRegStr HKLM "${UNKEY}" "QuietUninstallString" '"$INSTDIR\Desinstaller.exe" /S'
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)'
SectionEnd

Section "Uninstall"
  ; les chants de l'utilisateur (AppData et Documents) ne sont jamais effacés
  SetShellVarContext all
  nsExec::Exec 'taskkill /F /IM JBChordPilot.exe'
  Sleep 500
  Delete "$INSTDIR\JBChordPilot.exe"
  Delete "$INSTDIR\chordpilot.ico"
  Delete "$INSTDIR\Desinstaller.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\JB ChordPilot.lnk"
  Delete "$DESKTOP\JB ChordPilot.lnk"
  DeleteRegKey HKLM "${CLS}\.jbpilot"
  DeleteRegKey HKLM "${CLS}\JBChordPilot.Setup"
  DeleteRegKey HKLM "${UNKEY}"
SectionEnd
