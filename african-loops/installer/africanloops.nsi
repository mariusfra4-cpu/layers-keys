; Installateur African Loops Pro - NSIS (Modern UI 2) - fichier UTF-8 avec BOM
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"

!define APPNAME "African Loops Pro"
!define APPVER "1.0.0"
!define PUBLISHER "JB Praise"
!define EXENAME "African Loops Pro.exe"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\AfricanLoopsPro"
!define REGKEY "Software\JB Praise\African Loops Pro"

!ifndef PAYLOAD
  !define PAYLOAD "payload"
!endif

Name "${APPNAME}"
OutFile "African-Loops-Pro-Setup-${APPVER}.exe"
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\African Loops Pro"
InstallDirRegKey HKLM "${REGKEY}" "InstallDir"
BrandingText "African Loops Pro  ·  JB Praise"
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "1.0.0.0"
VIAddVersionKey /LANG=1036 "ProductName" "African Loops Pro"
VIAddVersionKey /LANG=1036 "CompanyName" "JB Praise"
VIAddVersionKey /LANG=1036 "FileDescription" "Installateur d'African Loops Pro"
VIAddVersionKey /LANG=1036 "FileVersion" "1.0.0"
VIAddVersionKey /LANG=1036 "ProductVersion" "1.0.0"
VIAddVersionKey /LANG=1036 "LegalCopyright" "© JB Praise"
VIAddVersionKey /LANG=1036 "OriginalFilename" "African-Loops-Pro-Setup-1.0.0.exe"

!define MUI_ICON "africanloops.ico"
!define MUI_UNICON "africanloops.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_HEADERIMAGE_UNBITMAP "header.bmp"
!define MUI_ABORTWARNING
; la langue choisie est retenue (mise à jour, désinstallation)
!define MUI_LANGDLL_REGISTRY_ROOT "HKLM"
!define MUI_LANGDLL_REGISTRY_KEY "${REGKEY}"
!define MUI_LANGDLL_REGISTRY_VALUENAME "InstallerLanguage"
!define MUI_LANGDLL_WINDOWTITLE "African Loops Pro"
!define MUI_LANGDLL_INFO "Choose your language / Choisissez votre langue / Elija su idioma / Escolha o seu idioma"
!define MUI_LANGDLL_ALWAYSSHOW

!define MUI_WELCOMEPAGE_TITLE "$(T_WELCOME_TITLE)"
!define MUI_WELCOMEPAGE_TEXT "$(T_WELCOME)"
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_TITLE "$(T_FINISH_TITLE)"
!define MUI_FINISHPAGE_TEXT "$(T_FINISH)"
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "$(T_RUN)"
!define MUI_FINISHPAGE_RUN_FUNCTION LancerAppli

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!define MUI_UNWELCOMEPAGE_TITLE "$(T_UNTITLE)"
!define MUI_UNWELCOMEPAGE_TEXT "$(T_UNTEXT)"
!insertmacro MUI_UNPAGE_WELCOME
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "Portuguese"
!insertmacro MUI_RESERVEFILE_LANGDLL

LangString T_CODE ${LANG_ENGLISH} "en"
LangString T_CODE ${LANG_FRENCH} "fr"
LangString T_CODE ${LANG_SPANISH} "es"
LangString T_CODE ${LANG_PORTUGUESE} "pt"

LangString T_WELCOME_TITLE ${LANG_ENGLISH} "Welcome to African Loops Pro"
LangString T_WELCOME_TITLE ${LANG_FRENCH} "Bienvenue dans African Loops Pro"
LangString T_WELCOME_TITLE ${LANG_SPANISH} "Bienvenido a African Loops Pro"
LangString T_WELCOME_TITLE ${LANG_PORTUGUESE} "Bem-vindo ao African Loops Pro"

LangString T_WELCOME ${LANG_ENGLISH} "The rhythms of the African continent, ready to play.$\r$\n$\r$\nAfrican Loops Pro brings you 359 drum and percussion loops: Afrobeat, Highlife, Coupé-Décalé, Ndombolo & Seben, Agbadja, Ghana and Nigeria Praise, Amapiano, Worship, 6/8 and more. Every loop is on the beat, ready for church, stage and studio.$\r$\n$\r$\nAdjustable tempo without changing pitch, 8-track mixer, professional effects, Set Live for your services and concerts, VST3 plugin for your music software.$\r$\n$\r$\nThis wizard will install African Loops Pro on your computer."
LangString T_WELCOME ${LANG_FRENCH} "Les rythmes du continent africain, prêts à jouer.$\r$\n$\r$\nAfrican Loops Pro vous offre 359 loops de batterie et de percussions : Afrobeat, Highlife, Coupé-Décalé, Ndombolo & Seben, Agbadja, Ghana et Nigeria Praise, Amapiano, Worship, 6/8 et bien d'autres. Chaque loop est calée sur le temps, prête pour l'église, la scène et le studio.$\r$\n$\r$\nTempo réglable sans changer la hauteur, mixer 8 pistes, effets professionnels, Set Live pour vos cultes et concerts, plugin VST3 pour votre logiciel de musique.$\r$\n$\r$\nCet assistant va installer African Loops Pro sur votre ordinateur."
LangString T_WELCOME ${LANG_SPANISH} "Los ritmos del continente africano, listos para tocar.$\r$\n$\r$\nAfrican Loops Pro le ofrece 359 loops de batería y percusión: Afrobeat, Highlife, Coupé-Décalé, Ndombolo & Seben, Agbadja, Ghana y Nigeria Praise, Amapiano, Worship, 6/8 y mucho más. Cada loop está a tiempo, listo para la iglesia, el escenario y el estudio.$\r$\n$\r$\nTempo ajustable sin cambiar el tono, mezclador de 8 pistas, efectos profesionales, Set en vivo para sus cultos y conciertos, plugin VST3 para su programa de música.$\r$\n$\r$\nEste asistente instalará African Loops Pro en su ordenador."
LangString T_WELCOME ${LANG_PORTUGUESE} "Os ritmos do continente africano, prontos a tocar.$\r$\n$\r$\nO African Loops Pro oferece 359 loops de bateria e percussão: Afrobeat, Highlife, Coupé-Décalé, Ndombolo & Seben, Agbadja, Ghana e Nigeria Praise, Amapiano, Worship, 6/8 e muito mais. Cada loop está no tempo, pronto para a igreja, o palco e o estúdio.$\r$\n$\r$\nTempo ajustável sem mudar a afinação, mesa de 8 pistas, efeitos profissionais, Set ao vivo para os seus cultos e concertos, plugin VST3 para o seu programa de música.$\r$\n$\r$\nEste assistente vai instalar o African Loops Pro no seu computador."

LangString T_FINISH_TITLE ${LANG_ENGLISH} "African Loops Pro is installed"
LangString T_FINISH_TITLE ${LANG_FRENCH} "African Loops Pro est installé"
LangString T_FINISH_TITLE ${LANG_SPANISH} "African Loops Pro está instalado"
LangString T_FINISH_TITLE ${LANG_PORTUGUESE} "O African Loops Pro está instalado"

LangString T_FINISH ${LANG_ENGLISH} "African Loops Pro is ready.$\r$\n$\r$\nOn first launch, send your computer's code to JB Praise to receive your licence key.$\r$\n$\r$\nIn your music software, rescan plugins if needed: African Loops Pro appears among the instruments."
LangString T_FINISH ${LANG_FRENCH} "African Loops Pro est prêt.$\r$\n$\r$\nAu premier lancement, envoyez le code de votre ordinateur à JB Praise pour recevoir votre clé de licence.$\r$\n$\r$\nDans votre logiciel de musique, relancez la recherche de plugins si besoin : African Loops Pro apparaît dans les instruments."
LangString T_FINISH ${LANG_SPANISH} "African Loops Pro está listo.$\r$\n$\r$\nAl primer inicio, envíe el código de su ordenador a JB Praise para recibir su clave de licencia.$\r$\n$\r$\nEn su programa de música, vuelva a buscar plugins si hace falta: African Loops Pro aparece entre los instrumentos."
LangString T_FINISH ${LANG_PORTUGUESE} "O African Loops Pro está pronto.$\r$\n$\r$\nNo primeiro arranque, envie o código do seu computador para JB Praise para receber a sua chave de licença.$\r$\n$\r$\nNo seu programa de música, procure novos plugins se necessário: o African Loops Pro aparece nos instrumentos."

LangString T_RUN ${LANG_ENGLISH} "Launch African Loops Pro"
LangString T_RUN ${LANG_FRENCH} "Lancer African Loops Pro"
LangString T_RUN ${LANG_SPANISH} "Iniciar African Loops Pro"
LangString T_RUN ${LANG_PORTUGUESE} "Abrir o African Loops Pro"

LangString T_UNTITLE ${LANG_ENGLISH} "Uninstall African Loops Pro"
LangString T_UNTITLE ${LANG_FRENCH} "Désinstaller African Loops Pro"
LangString T_UNTITLE ${LANG_SPANISH} "Desinstalar African Loops Pro"
LangString T_UNTITLE ${LANG_PORTUGUESE} "Desinstalar o African Loops Pro"

LangString T_UNTEXT ${LANG_ENGLISH} "This wizard will remove African Loops Pro, its plugin and its loop library from your computer.$\r$\n$\r$\nYour own loops and your licence are kept."
LangString T_UNTEXT ${LANG_FRENCH} "Cet assistant va retirer African Loops Pro, son plugin et sa bibliothèque de loops de votre ordinateur.$\r$\n$\r$\nVos propres loops et votre licence sont gardées."
LangString T_UNTEXT ${LANG_SPANISH} "Este asistente quitará African Loops Pro, su plugin y su biblioteca de loops de su ordenador.$\r$\n$\r$\nSus propios loops y su licencia se conservan."
LangString T_UNTEXT ${LANG_PORTUGUESE} "Este assistente vai remover o African Loops Pro, o seu plugin e a biblioteca de loops do seu computador.$\r$\n$\r$\nOs seus próprios loops e a sua licença são mantidos."

LangString DESC_APP ${LANG_ENGLISH} "African Loops Pro standalone app and its library of 359 loops (required)."
LangString DESC_APP ${LANG_FRENCH} "Le logiciel African Loops Pro et sa bibliothèque de 359 loops (obligatoire)."
LangString DESC_APP ${LANG_SPANISH} "El programa African Loops Pro y su biblioteca de 359 loops (obligatorio)."
LangString DESC_APP ${LANG_PORTUGUESE} "O programa African Loops Pro e a sua biblioteca de 359 loops (obrigatório)."

LangString DESC_VST ${LANG_ENGLISH} "VST3 plugin for FL Studio, Ableton Live, Cubase, Studio One, Reaper... Installed in C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_FRENCH} "Le plugin VST3 pour FL Studio, Ableton Live, Cubase, Studio One, Reaper... Installé dans C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_SPANISH} "Plugin VST3 para FL Studio, Ableton Live, Cubase, Studio One, Reaper... Se instala en C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_PORTUGUESE} "Plugin VST3 para FL Studio, Ableton Live, Cubase, Studio One, Reaper... Instalado em C:\Program Files\Common Files\VST3."

LangString T_64 ${LANG_ENGLISH} "African Loops Pro requires 64-bit Windows."
LangString T_64 ${LANG_FRENCH} "African Loops Pro demande un Windows 64 bits."
LangString T_64 ${LANG_SPANISH} "African Loops Pro necesita Windows de 64 bits."
LangString T_64 ${LANG_PORTUGUESE} "O African Loops Pro precisa do Windows de 64 bits."

LangString T_UNLINK ${LANG_ENGLISH} "Uninstall African Loops Pro"
LangString T_UNLINK ${LANG_FRENCH} "Désinstaller African Loops Pro"
LangString T_UNLINK ${LANG_SPANISH} "Desinstalar African Loops Pro"
LangString T_UNLINK ${LANG_PORTUGUESE} "Desinstalar o African Loops Pro"

LangString T_CLOSE ${LANG_ENGLISH} "Closing African Loops Pro if it is open..."
LangString T_CLOSE ${LANG_FRENCH} "Fermeture d'African Loops Pro s'il est ouvert..."
LangString T_CLOSE ${LANG_SPANISH} "Cerrando African Loops Pro si está abierto..."
LangString T_CLOSE ${LANG_PORTUGUESE} "A fechar o African Loops Pro se estiver aberto..."

LangString T_LIB ${LANG_ENGLISH} "Installing the loop library..."
LangString T_LIB ${LANG_FRENCH} "Installation de la bibliothèque de loops..."
LangString T_LIB ${LANG_SPANISH} "Instalando la biblioteca de loops..."
LangString T_LIB ${LANG_PORTUGUESE} "A instalar a biblioteca de loops..."

LangString T_VST ${LANG_ENGLISH} "Installing the VST3 plugin..."
LangString T_VST ${LANG_FRENCH} "Installation du plugin VST3..."
LangString T_VST ${LANG_SPANISH} "Instalando el plugin VST3..."
LangString T_VST ${LANG_PORTUGUESE} "A instalar o plugin VST3..."

Function LancerAppli
  ; lance le logiciel avec les droits normaux de l'utilisateur, pas ceux de l'installateur
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\${EXENAME}"'
FunctionEnd

Function .onInit
  SetRegView 64
  !insertmacro MUI_LANGDLL_DISPLAY
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "$(T_64)"
    Abort
  ${EndIf}
  SetRegView 64
  StrCpy $INSTDIR "$PROGRAMFILES64\African Loops Pro"
  ReadRegStr $0 HKLM "${REGKEY}" "InstallDir"
  ${If} $0 != ""
    StrCpy $INSTDIR $0
  ${EndIf}
FunctionEnd

Function FermerAppli
  ; ferme proprement le logiciel s'il est ouvert, puis de force s'il ne répond pas
  nsExec::Exec 'taskkill /IM "${EXENAME}" /T'
  Pop $0
  Sleep 1500
  nsExec::Exec 'taskkill /F /IM "${EXENAME}" /T'
  Pop $0
  Sleep 500
FunctionEnd

Section "African Loops Pro" SecApp
  SectionIn RO
  SetShellVarContext all
  DetailPrint "$(T_CLOSE)"
  Call FermerAppli

  SetOutPath "$INSTDIR"
  SetOverwrite on
  File "${PAYLOAD}\${EXENAME}"
  File "africanloops.ico"
  File "/oname=Lisez-moi - Read me.txt" "${PAYLOAD}\INSTALLER.txt"
  WriteUninstaller "$INSTDIR\Desinstaller.exe"

  ; dossier commun de la licence (le logiciel et le VST3 partagent la même licence ; elle est gardée à la désinstallation)
  ReadEnvStr $1 "ProgramData"
  StrCmp $1 "" +7
    CreateDirectory "$1\JB Praise\African Loops"
    FileOpen $3 "$1\JB Praise\African Loops\langue.txt" w
    FileWrite $3 "$(T_CODE)"
    FileClose $3
    nsExec::Exec 'icacls "$1\JB Praise" /grant *S-1-5-32-545:(OI)(CI)M /T /C /Q'
    Pop $2

!if /FileExists "${PAYLOAD}\AfricanLoops.alpack"
  ; bibliothèque de loops intégrée (chiffrée : lisible seulement par African Loops Pro avec une licence)
  DetailPrint "$(T_LIB)"
  ReadEnvStr $1 "ProgramData"
  ${If} $1 == ""
    StrCpy $1 "C:\ProgramData"
  ${EndIf}
  CreateDirectory "$1\JB Praise\African Loops"
  SetOutPath "$1\JB Praise\African Loops"
  File "${PAYLOAD}\AfricanLoops.alpack"
  SetOutPath "$INSTDIR"
!endif

  ; raccourcis
  CreateDirectory "$SMPROGRAMS\African Loops Pro"
  CreateShortcut "$SMPROGRAMS\African Loops Pro\African Loops Pro.lnk" "$INSTDIR\${EXENAME}" "" "$INSTDIR\africanloops.ico" 0
  CreateShortcut "$SMPROGRAMS\African Loops Pro\$(T_UNLINK).lnk" "$INSTDIR\Desinstaller.exe" "" "$INSTDIR\africanloops.ico" 0
  CreateShortcut "$DESKTOP\African Loops Pro.lnk" "$INSTDIR\${EXENAME}" "" "$INSTDIR\africanloops.ico" 0

  ; « Applications installées » de Windows
  WriteRegStr HKLM "${REGKEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "African Loops Pro"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${APPVER}"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$INSTDIR\africanloops.ico"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\Desinstaller.exe"'
  WriteRegStr HKLM "${UNKEY}" "QuietUninstallString" '"$INSTDIR\Desinstaller.exe" /S'
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
SectionEnd

Section "Plugin VST3" SecVST
  ; le plugin est un dossier « African Loops Pro.vst3 » : l'ancienne version est d'abord retirée
  DetailPrint "$(T_VST)"
  RMDir /r "$COMMONFILES64\VST3\African Loops Pro.vst3"
  SetOutPath "$COMMONFILES64\VST3"
  SetOverwrite on
  File /r "${PAYLOAD}\African Loops Pro.vst3"
  WriteRegDWORD HKLM "${REGKEY}" "VST3" 1
SectionEnd

Section "-Taille"
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  ${GetSize} "$COMMONFILES64\VST3\African Loops Pro.vst3" "/S=0K" $3 $1 $2
  IntOp $0 $0 + $3
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKLM "${UNKEY}" "EstimatedSize" "$0"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp} $(DESC_APP)
  !insertmacro MUI_DESCRIPTION_TEXT ${SecVST} $(DESC_VST)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function un.onInit
  SetRegView 64
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "Uninstall"
  SetShellVarContext all
  nsExec::Exec 'taskkill /F /IM "${EXENAME}" /T'
  Pop $0
  Sleep 500
  Delete "$INSTDIR\${EXENAME}"
  Delete "$INSTDIR\africanloops.ico"
  Delete "$INSTDIR\Lisez-moi - Read me.txt"
  Delete "$INSTDIR\Lisez-moi.txt"
  Delete "$INSTDIR\Desinstaller.exe"
  RMDir "$INSTDIR"

  RMDir /r "$COMMONFILES64\VST3\African Loops Pro.vst3"

  ; bibliothèque intégrée (la licence, elle, est gardée)
  ReadEnvStr $1 "ProgramData"
  ${If} $1 != ""
    Delete "$1\JB Praise\African Loops\AfricanLoops.alpack"
    Delete "$1\JB Praise\African Loops\langue.txt"
  ${EndIf}

  Delete "$SMPROGRAMS\African Loops Pro\African Loops Pro.lnk"
  Delete "$SMPROGRAMS\African Loops Pro\*.lnk"
  RMDir "$SMPROGRAMS\African Loops Pro"
  Delete "$DESKTOP\African Loops Pro.lnk"

  DeleteRegKey HKLM "${UNKEY}"
  DeleteRegKey HKLM "${REGKEY}"
  DeleteRegKey /ifempty HKLM "Software\JB Praise"

  ; fichiers temporaires du glisser-déposer (vos loops ne sont jamais touchées)
  SetShellVarContext current
  RMDir /r "$TEMP\African Loops"
SectionEnd
