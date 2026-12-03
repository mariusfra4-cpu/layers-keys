; Installateur Layers Keys - By JB Praise - NSIS (Modern UI 2) - fichier UTF-8 avec BOM
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"

!define APPNAME "Layers Keys"
!define APPVER "1.0.1"
!define PUBLISHER "JB Praise"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LayersKeys"
!define OLDUNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LayersKeys"

!ifndef PAYLOAD
  !define PAYLOAD "payload"
!endif

Name "${APPNAME}"
OutFile "Layers-Keys-Setup-${APPVER}.exe"
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\Layers Keys"
InstallDirRegKey HKLM "Software\JB Praise\Layers Keys" "InstallDir"
BrandingText "By JB Praise - for church musician"
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "1.0.1.0"
VIAddVersionKey /LANG=1036 "ProductName" "Layers Keys"
VIAddVersionKey /LANG=1036 "CompanyName" "JB Praise"
VIAddVersionKey /LANG=1036 "FileDescription" "Installateur de Layers Keys"
VIAddVersionKey /LANG=1036 "FileVersion" "1.0.1"
VIAddVersionKey /LANG=1036 "ProductVersion" "1.0.1"
VIAddVersionKey /LANG=1036 "LegalCopyright" "© JB Praise"
VIAddVersionKey /LANG=1036 "OriginalFilename" "Layers-Keys-Setup-1.0.1.exe"

!define MUI_ICON "layerskeys.ico"
!define MUI_UNICON "layerskeys.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_HEADERIMAGE_UNBITMAP "header.bmp"
!define MUI_ABORTWARNING

; choix de la langue au tout début (proposée d'après Windows, gardée pour la désinstallation)
!define MUI_LANGDLL_ALLLANGUAGES
!define MUI_LANGDLL_REGISTRY_ROOT "HKLM"
!define MUI_LANGDLL_REGISTRY_KEY "Software\JB Praise\Layers Keys"
!define MUI_LANGDLL_REGISTRY_VALUENAME "InstallerLanguage"
!define MUI_LANGDLL_WINDOWTITLE "Layers Keys ${APPVER}"
!define MUI_LANGDLL_INFO "Choisissez une langue · Choose a language$\r$\nElige un idioma · Escolha um idioma"

Var SonsDir     ; dossier de sons choisi
Var SonsWrite   ; 1 = Layers Keys l'analysera au premier démarrage
Var LangCode    ; fr, en, es, pt (transmis au logiciel)
Var hSonsDir
Var hSonsBrowse
Var hSonsScan
Var hSonsLater

!define MUI_WELCOMEPAGE_TITLE "$(T_WELCOME)"
!define MUI_WELCOMEPAGE_TEXT "$(T_WELCOME_TEXT)"
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_TITLE "$(T_FINISH)"
!define MUI_FINISHPAGE_TEXT "$(T_FINISH_TEXT)"
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "$(T_RUN)"
!define MUI_FINISHPAGE_RUN_FUNCTION LancerAppli

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
Page custom PageSons PageSonsLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!define MUI_UNWELCOMEPAGE_TITLE "$(T_UNWELCOME)"
!define MUI_UNWELCOMEPAGE_TEXT "$(T_UNWELCOME_TEXT)"
!insertmacro MUI_UNPAGE_WELCOME
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "PortugueseBR"
!insertmacro MUI_RESERVEFILE_LANGDLL

; ---------------------------------------------------------------- textes (français, anglais, espagnol, portugais)
LangString T_WELCOME ${LANG_FRENCH} "Bienvenue dans Layers Keys"
LangString T_WELCOME ${LANG_ENGLISH} "Welcome to Layers Keys"
LangString T_WELCOME ${LANG_SPANISH} "Bienvenido a Layers Keys"
LangString T_WELCOME ${LANG_PORTUGUESEBR} "Bem-vindo ao Layers Keys"

LangString T_WELCOME_TEXT ${LANG_FRENCH} "Layers Keys est un piano et sampler à couches pour musiciens d'église : jusqu'à 8 sons superposés, SoundFont (SF2), WAV et MP3, presets, reverb et clavier MIDI.$\r$\n$\r$\nCet assistant va l'installer sur votre ordinateur, avec le plugin VST3 pour Ableton et les autres logiciels de musique.$\r$\n$\r$\nBy JB Praise — for church musician."
LangString T_WELCOME_TEXT ${LANG_ENGLISH} "Layers Keys is a layered piano and sampler for church musicians: up to 8 stacked sounds, SoundFont (SF2), WAV and MP3, presets, reverb and MIDI keyboard.$\r$\n$\r$\nThis wizard will install it on your computer, with the VST3 plugin for Ableton and other music software.$\r$\n$\r$\nBy JB Praise — for church musician."
LangString T_WELCOME_TEXT ${LANG_SPANISH} "Layers Keys es un piano y sampler por capas para músicos de iglesia: hasta 8 sonidos superpuestos, SoundFont (SF2), WAV y MP3, presets, reverb y teclado MIDI.$\r$\n$\r$\nEste asistente lo instalará en tu ordenador, con el plugin VST3 para Ableton y otros programas de música.$\r$\n$\r$\nBy JB Praise — for church musician."
LangString T_WELCOME_TEXT ${LANG_PORTUGUESEBR} "O Layers Keys é um piano e sampler em camadas para músicos de igreja: até 8 sons sobrepostos, SoundFont (SF2), WAV e MP3, presets, reverb e teclado MIDI.$\r$\n$\r$\nEste assistente vai instalá-lo no seu computador, com o plugin VST3 para Ableton e outros programas de música.$\r$\n$\r$\nBy JB Praise — for church musician."

LangString T_FINISH ${LANG_FRENCH} "Layers Keys est installé"
LangString T_FINISH ${LANG_ENGLISH} "Layers Keys is installed"
LangString T_FINISH ${LANG_SPANISH} "Layers Keys está instalado"
LangString T_FINISH ${LANG_PORTUGUESEBR} "O Layers Keys está instalado"

LangString T_FINISH_TEXT ${LANG_FRENCH} "À la première ouverture, Layers Keys analyse ton dossier de sons (une seule fois). Ensuite, tous tes sons sont dans « Choisir un son », dans le logiciel et dans le plugin."
LangString T_FINISH_TEXT ${LANG_ENGLISH} "The first time it opens, Layers Keys scans your sound folder (only once). After that, all your sounds are in “Choose a sound”, in the app and in the plugin."
LangString T_FINISH_TEXT ${LANG_SPANISH} "La primera vez que se abre, Layers Keys analiza tu carpeta de sonidos (solo una vez). Después, todos tus sonidos están en «Elegir un sonido», en el programa y en el plugin."
LangString T_FINISH_TEXT ${LANG_PORTUGUESEBR} "Na primeira abertura, o Layers Keys analisa a sua pasta de sons (só uma vez). Depois, todos os seus sons estão em «Escolher um som», no programa e no plugin."

LangString T_RUN ${LANG_FRENCH} "Lancer Layers Keys"
LangString T_RUN ${LANG_ENGLISH} "Launch Layers Keys"
LangString T_RUN ${LANG_SPANISH} "Abrir Layers Keys"
LangString T_RUN ${LANG_PORTUGUESEBR} "Abrir o Layers Keys"

LangString T_UNWELCOME ${LANG_FRENCH} "Désinstaller Layers Keys"
LangString T_UNWELCOME ${LANG_ENGLISH} "Uninstall Layers Keys"
LangString T_UNWELCOME ${LANG_SPANISH} "Desinstalar Layers Keys"
LangString T_UNWELCOME ${LANG_PORTUGUESEBR} "Desinstalar o Layers Keys"

LangString T_UNWELCOME_TEXT ${LANG_FRENCH} "Cet assistant va retirer Layers Keys et son plugin VST3 de votre ordinateur.$\r$\n$\r$\nVos sons, presets et projets ne sont pas effacés sans votre accord."
LangString T_UNWELCOME_TEXT ${LANG_ENGLISH} "This wizard will remove Layers Keys and its VST3 plugin from your computer.$\r$\n$\r$\nYour sounds, presets and projects are never deleted without your consent."
LangString T_UNWELCOME_TEXT ${LANG_SPANISH} "Este asistente quitará Layers Keys y su plugin VST3 de tu ordenador.$\r$\n$\r$\nTus sonidos, presets y proyectos no se borran sin tu permiso."
LangString T_UNWELCOME_TEXT ${LANG_PORTUGUESEBR} "Este assistente vai remover o Layers Keys e o seu plugin VST3 do seu computador.$\r$\n$\r$\nOs seus sons, presets e projetos não são apagados sem a sua autorização."

LangString T_UNDATA ${LANG_FRENCH} "Voulez-vous aussi effacer vos réglages, sons et presets Layers Keys ?$\r$\n$\r$\nDossier : $APPDATA\LayersKeys$\r$\n$\r$\nChoisissez « Non » pour les conserver (recommandé si vous comptez réinstaller)."
LangString T_UNDATA ${LANG_ENGLISH} "Do you also want to delete your Layers Keys settings, sounds and presets?$\r$\n$\r$\nFolder: $APPDATA\LayersKeys$\r$\n$\r$\nChoose “No” to keep them (recommended if you plan to reinstall)."
LangString T_UNDATA ${LANG_SPANISH} "¿Quieres borrar también tus ajustes, sonidos y presets de Layers Keys?$\r$\n$\r$\nCarpeta: $APPDATA\LayersKeys$\r$\n$\r$\nElige «No» para conservarlos (recomendado si vas a reinstalar)."
LangString T_UNDATA ${LANG_PORTUGUESEBR} "Deseja também apagar os seus ajustes, sons e presets do Layers Keys?$\r$\n$\r$\nPasta: $APPDATA\LayersKeys$\r$\n$\r$\nEscolha «Não» para mantê-los (recomendado se for reinstalar)."

LangString SEC_VST ${LANG_FRENCH} "Plugin VST3 (Ableton Live et autres)"
LangString SEC_VST ${LANG_ENGLISH} "VST3 plugin (Ableton Live and others)"
LangString SEC_VST ${LANG_SPANISH} "Plugin VST3 (Ableton Live y otros)"
LangString SEC_VST ${LANG_PORTUGUESEBR} "Plugin VST3 (Ableton Live e outros)"

LangString DESC_APP ${LANG_FRENCH} "Le logiciel Layers Keys (obligatoire)."
LangString DESC_APP ${LANG_ENGLISH} "The Layers Keys application (required)."
LangString DESC_APP ${LANG_SPANISH} "El programa Layers Keys (obligatorio)."
LangString DESC_APP ${LANG_PORTUGUESEBR} "O programa Layers Keys (obrigatório)."
LangString DESC_VST ${LANG_FRENCH} "Le plugin VST3 pour Ableton Live et les autres logiciels de musique. Installé dans C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_ENGLISH} "The VST3 plugin for Ableton Live and other music software. Installed in C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_SPANISH} "El plugin VST3 para Ableton Live y otros programas de música. Se instala en C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_PORTUGUESEBR} "O plugin VST3 para Ableton Live e outros programas de música. Instalado em C:\Program Files\Common Files\VST3."

; page « dossier de sons »
LangString S_TITLE ${LANG_FRENCH} "Ton dossier de sons"
LangString S_TITLE ${LANG_ENGLISH} "Your sound folder"
LangString S_TITLE ${LANG_SPANISH} "Tu carpeta de sonidos"
LangString S_TITLE ${LANG_PORTUGUESEBR} "A sua pasta de sons"
LangString S_SUB ${LANG_FRENCH} "Layers Keys analysera tes sons au premier démarrage."
LangString S_SUB ${LANG_ENGLISH} "Layers Keys will scan your sounds the first time it starts."
LangString S_SUB ${LANG_SPANISH} "Layers Keys analizará tus sonidos en el primer inicio."
LangString S_SUB ${LANG_PORTUGUESEBR} "O Layers Keys vai analisar os seus sons na primeira abertura."
LangString S_TEXT ${LANG_FRENCH} "Où sont tes sons (SoundFonts SF2 / SF3, WAV, MP3) ?$\r$\nLayers Keys analyse ce dossier et ses sous-dossiers, puis range tout seul les pianos, orgues, pads, strings… Tu les retrouves directement dans « Choisir un son », dans le logiciel et dans le plugin (VST3)."
LangString S_TEXT ${LANG_ENGLISH} "Where are your sounds (SF2 / SF3 SoundFonts, WAV, MP3)?$\r$\nLayers Keys scans this folder and its subfolders, then sorts the pianos, organs, pads, strings… by itself. You find them right away in “Choose a sound”, in the app and in the plugin (VST3)."
LangString S_TEXT ${LANG_SPANISH} "¿Dónde están tus sonidos (SoundFonts SF2 / SF3, WAV, MP3)?$\r$\nLayers Keys analiza esta carpeta y sus subcarpetas, y ordena solo los pianos, órganos, pads, cuerdas… Los encuentras enseguida en «Elegir un sonido», en el programa y en el plugin (VST3)."
LangString S_TEXT ${LANG_PORTUGUESEBR} "Onde estão os seus sons (SoundFonts SF2 / SF3, WAV, MP3)?$\r$\nO Layers Keys analisa esta pasta e as subpastas e organiza sozinho os pianos, órgãos, pads, cordas… Encontra-os logo em «Escolher um som», no programa e no plugin (VST3)."
LangString S_GROUP ${LANG_FRENCH} "Dossier de sons"
LangString S_GROUP ${LANG_ENGLISH} "Sound folder"
LangString S_GROUP ${LANG_SPANISH} "Carpeta de sonidos"
LangString S_GROUP ${LANG_PORTUGUESEBR} "Pasta de sons"
LangString S_BROWSE ${LANG_FRENCH} "Parcourir..."
LangString S_BROWSE ${LANG_ENGLISH} "Browse..."
LangString S_BROWSE ${LANG_SPANISH} "Examinar..."
LangString S_BROWSE ${LANG_PORTUGUESEBR} "Procurar..."
LangString S_SCAN ${LANG_FRENCH} "Analyser mes sons au premier démarrage (recommandé)"
LangString S_SCAN ${LANG_ENGLISH} "Scan my sounds on first launch (recommended)"
LangString S_SCAN ${LANG_SPANISH} "Analizar mis sonidos en el primer inicio (recomendado)"
LangString S_SCAN ${LANG_PORTUGUESEBR} "Analisar os meus sons na primeira abertura (recomendado)"
LangString S_LATER ${LANG_FRENCH} "Je n'ai pas encore de sons : je choisirai plus tard"
LangString S_LATER ${LANG_ENGLISH} "I don't have sounds yet: I'll choose later"
LangString S_LATER ${LANG_SPANISH} "Aún no tengo sonidos: elegiré más tarde"
LangString S_LATER ${LANG_PORTUGUESEBR} "Ainda não tenho sons: escolho mais tarde"
LangString S_PICK ${LANG_FRENCH} "Choisis le dossier qui contient tes sons"
LangString S_PICK ${LANG_ENGLISH} "Choose the folder that contains your sounds"
LangString S_PICK ${LANG_SPANISH} "Elige la carpeta que contiene tus sonidos"
LangString S_PICK ${LANG_PORTUGUESEBR} "Escolha a pasta que contém os seus sons"
LangString S_EMPTY ${LANG_FRENCH} "Choisis un dossier de sons, ou coche « Je n'ai pas encore de sons »."
LangString S_EMPTY ${LANG_ENGLISH} "Choose a sound folder, or tick “I don't have sounds yet”."
LangString S_EMPTY ${LANG_SPANISH} "Elige una carpeta de sonidos, o marca «Aún no tengo sonidos»."
LangString S_EMPTY ${LANG_PORTUGUESEBR} "Escolha uma pasta de sons, ou marque «Ainda não tenho sons»."

; ---------------------------------------------------------------- page « dossier de sons »
Function PageSons
  !insertmacro MUI_HEADER_TEXT "$(S_TITLE)" "$(S_SUB)"
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 58u "$(S_TEXT)"
  Pop $0
  ${NSD_CreateGroupBox} 0 64u 100% 36u "$(S_GROUP)"
  Pop $0
  ${NSD_CreateDirRequest} 8u 78u 70% 13u "$SonsDir"
  Pop $hSonsDir
  ${NSD_CreateBrowseButton} 76% 77u 21% 15u "$(S_BROWSE)"
  Pop $hSonsBrowse
  ${NSD_OnClick} $hSonsBrowse SonsBrowse
  ${NSD_CreateCheckbox} 4u 108u 96% 12u "$(S_SCAN)"
  Pop $hSonsScan
  ${NSD_CreateCheckbox} 4u 122u 96% 12u "$(S_LATER)"
  Pop $hSonsLater
  ${NSD_OnClick} $hSonsLater SonsLaterClick
  ${NSD_OnClick} $hSonsScan SonsScanClick
  ${If} $SonsWrite == 1
    ${NSD_Check} $hSonsScan
  ${Else}
    ${NSD_Check} $hSonsLater
    EnableWindow $hSonsDir 0
    EnableWindow $hSonsBrowse 0
  ${EndIf}
  nsDialogs::Show
FunctionEnd

Function SonsBrowse
  ${NSD_GetText} $hSonsDir $0
  nsDialogs::SelectFolderDialog "$(S_PICK)" "$0"
  Pop $0
  ${If} $0 != error
  ${AndIf} $0 != ""
    ${NSD_SetText} $hSonsDir "$0"
  ${EndIf}
FunctionEnd

Function SonsLaterClick
  ${NSD_GetState} $hSonsLater $0
  ${If} $0 == ${BST_CHECKED}
    ${NSD_Uncheck} $hSonsScan
    EnableWindow $hSonsDir 0
    EnableWindow $hSonsBrowse 0
  ${Else}
    ${NSD_Check} $hSonsScan
    EnableWindow $hSonsDir 1
    EnableWindow $hSonsBrowse 1
  ${EndIf}
FunctionEnd

Function SonsScanClick
  ${NSD_GetState} $hSonsScan $0
  ${If} $0 == ${BST_CHECKED}
    ${NSD_Uncheck} $hSonsLater
    EnableWindow $hSonsDir 1
    EnableWindow $hSonsBrowse 1
  ${Else}
    ${NSD_Check} $hSonsLater
    EnableWindow $hSonsDir 0
    EnableWindow $hSonsBrowse 0
  ${EndIf}
FunctionEnd

Function PageSonsLeave
  ${NSD_GetText} $hSonsDir $SonsDir
  ${NSD_GetState} $hSonsScan $0
  ${If} $0 == ${BST_CHECKED}
    ${If} $SonsDir == ""
      MessageBox MB_OK|MB_ICONINFORMATION "$(S_EMPTY)"
      Abort
    ${EndIf}
    StrCpy $SonsWrite 1
  ${Else}
    StrCpy $SonsWrite 0
  ${EndIf}
FunctionEnd

; écrit une ligne en UTF-16 (avec BOM) : les chemins avec accents restent justes
Function EcrireTexte ; $R8 = fichier, $R9 = texte
  ClearErrors
  FileOpen $R7 "$R8" w
  IfErrors fin
  FileWriteWord $R7 0xFEFF
  FileWriteUTF16LE $R7 "$R9"
  FileClose $R7
  fin:
FunctionEnd

Function LancerAppli
  ; lance le logiciel avec les droits normaux de l'utilisateur, pas ceux de l'installateur
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\LayersKeys.exe"'
FunctionEnd

Function .onInit
  ; langue : choisie au début (pas en mode silencieux, où /LANGUE=fr|en|es|pt peut la donner)
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/LANGUE=" $R1
  ${IfNot} ${Errors}
    ${If} $R1 == "en"
      StrCpy $LANGUAGE ${LANG_ENGLISH}
    ${ElseIf} $R1 == "es"
      StrCpy $LANGUAGE ${LANG_SPANISH}
    ${ElseIf} $R1 == "pt"
      StrCpy $LANGUAGE ${LANG_PORTUGUESEBR}
    ${Else}
      StrCpy $LANGUAGE ${LANG_FRENCH}
    ${EndIf}
  ${Else}
    !insertmacro MUI_LANGDLL_DISPLAY
  ${EndIf}
  ; dossier de sons : « Layers Keys Sounds » dans Musique par défaut ; /SONS=chemin en mode silencieux
  SetShellVarContext current
  StrCpy $SonsDir "$MUSIC\Layers Keys Sounds"
  StrCpy $SonsWrite 1
  ClearErrors
  ${GetOptions} $R0 "/SONS=" $R1
  ${IfNot} ${Errors}
    StrCpy $SonsDir $R1
  ${ElseIf} ${Silent}
    StrCpy $SonsWrite 0 ; installation silencieuse sans /SONS= : rien n'est imposé au logiciel
  ${EndIf}
  ${If} ${RunningX64}
    SetRegView 64
    StrCpy $INSTDIR "$PROGRAMFILES64\Layers Keys"
    ReadRegStr $0 HKLM "Software\JB Praise\Layers Keys" "InstallDir"
    ${If} $0 != ""
      StrCpy $INSTDIR $0
    ${EndIf}
  ${Else}
    StrCpy $INSTDIR "$PROGRAMFILES\Layers Keys"
  ${EndIf}
FunctionEnd

Function FermerAppli
  ; ferme proprement le logiciel s'il est ouvert, puis de force s'il ne répond pas
  nsExec::Exec 'taskkill /IM LayersKeys.exe /T'
  nsExec::Exec 'taskkill /IM LayersKeys64.exe /T'
  nsExec::Exec 'taskkill /IM LayersKeys32.exe /T'
  Sleep 1500
  nsExec::Exec 'taskkill /F /IM LayersKeys.exe /T'
  nsExec::Exec 'taskkill /F /IM LayersKeys64.exe /T'
  nsExec::Exec 'taskkill /F /IM LayersKeys32.exe /T'
  Sleep 500
FunctionEnd

Section "Layers Keys" SecApp
  SectionIn RO
  SetShellVarContext all
  DetailPrint "Fermeture de Layers Keys s'il est ouvert..."
  Call FermerAppli

  ; ancienne version installée dans le profil utilisateur (ancien installateur) : retirée proprement
  ReadRegStr $1 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LayersKeys" "InstallLocation"
  ${If} $1 != ""
    DetailPrint "Remplacement de l'ancienne installation..."
    Delete "$1\LayersKeys.exe"
    Delete "$1\LayersKeys64.exe"
    Delete "$1\LayersKeys32.exe"
    Delete "$1\Désinstaller.exe"
    Delete "$1\unins.exe"
    RMDir "$1"
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\LayersKeys"
  ${EndIf}
  Delete "$DESKTOP\Layers Keys.lnk"
  Delete "$SMPROGRAMS\Layers Keys.lnk"

  ; fichiers du programme (seulement les nôtres : les sons, presets et projets ne sont jamais touchés)
  Delete "$INSTDIR\LayersKeys64.exe"
  Delete "$INSTDIR\LayersKeys32.exe"
  SetOutPath "$INSTDIR"
  SetOverwrite on
  ${If} ${RunningX64}
    File "/oname=LayersKeys.exe" "${PAYLOAD}\LayersKeys64.exe"
  ${Else}
    File "/oname=LayersKeys.exe" "${PAYLOAD}\LayersKeys32.exe"
  ${EndIf}
  File "/oname=LayersKeys.ico" "layerskeys.ico"
  WriteUninstaller "$INSTDIR\Desinstaller.exe"

  ; dossier commun de la licence (l'application et le VST3 partagent la même licence ; elle est conservée à la désinstallation)
  ReadEnvStr $1 "ProgramData"
  ${If} $1 != ""
    CreateDirectory "$1\JB Praise\Layers Keys"
    nsExec::Exec 'icacls "$1\JB Praise" /grant *S-1-5-32-545:(OI)(CI)M /T /C /Q'
    Pop $2
    ; dossier de sons et langue, lus par le logiciel et le plugin à leur premier démarrage
    ${If} $LANGUAGE == ${LANG_ENGLISH}
      StrCpy $LangCode "en"
    ${ElseIf} $LANGUAGE == ${LANG_SPANISH}
      StrCpy $LangCode "es"
    ${ElseIf} $LANGUAGE == ${LANG_PORTUGUESEBR}
      StrCpy $LangCode "pt"
    ${Else}
      StrCpy $LangCode "fr"
    ${EndIf}
    ${IfNot} ${Silent}
    ${OrIf} $SonsWrite == 1
      StrCpy $R8 "$1\JB Praise\Layers Keys\langue.txt"
      StrCpy $R9 $LangCode
      Call EcrireTexte
    ${EndIf}
    ${If} $SonsWrite == 1
      CreateDirectory "$SonsDir"
      DetailPrint "$(S_GROUP) : $SonsDir"
      StrCpy $R8 "$1\JB Praise\Layers Keys\dossier-sons.txt"
      StrCpy $R9 $SonsDir
      Call EcrireTexte
    ${ElseIfNot} ${Silent}
      SetShellVarContext current
      CreateDirectory "$MUSIC\Layers Keys Sounds" ; prêt à recevoir les sons plus tard
      SetShellVarContext all
    ${EndIf}
  ${EndIf}

  ; raccourcis
  CreateDirectory "$SMPROGRAMS\Layers Keys"
  Delete "$SMPROGRAMS\Layers Keys\Layers Keys.lnk"
  CreateShortcut "$SMPROGRAMS\Layers Keys\Layers Keys.lnk" "$INSTDIR\LayersKeys.exe" "" "$INSTDIR\LayersKeys.ico" 0
  CreateShortcut "$SMPROGRAMS\Layers Keys\Désinstaller Layers Keys.lnk" "$INSTDIR\Desinstaller.exe" "" "$INSTDIR\LayersKeys.ico" 0
  CreateShortcut "$DESKTOP\Layers Keys.lnk" "$INSTDIR\LayersKeys.exe" "" "$INSTDIR\LayersKeys.ico" 0

  ; « Applications installées » de Windows
  WriteRegStr HKLM "Software\JB Praise\Layers Keys" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "Layers Keys"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${APPVER}"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$INSTDIR\LayersKeys.ico"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\Desinstaller.exe"'
  WriteRegStr HKLM "${UNKEY}" "QuietUninstallString" '"$INSTDIR\Desinstaller.exe" /S'
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKLM "${UNKEY}" "EstimatedSize" "$0"
SectionEnd

Section "$(SEC_VST)" SecVST
  ${If} ${RunningX64}
    SetOutPath "$COMMONFILES64\VST3\Layers Keys.vst3\Contents\x86_64-win"
    SetOverwrite try
    File "/oname=Layers Keys.vst3" "${PAYLOAD}\LayersKeys.vst3"
    WriteRegDWORD HKLM "Software\JB Praise\Layers Keys" "VST3" 1
  ${Else}
    DetailPrint "Le plugin VST3 demande un Windows 64 bits : ignoré."
  ${EndIf}
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp} $(DESC_APP)
  !insertmacro MUI_DESCRIPTION_TEXT ${SecVST} $(DESC_VST)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function un.onInit
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "Uninstall"
  SetShellVarContext all
  nsExec::Exec 'taskkill /F /IM LayersKeys.exe /T'
  Sleep 500
  Delete "$INSTDIR\LayersKeys.exe"
  Delete "$INSTDIR\LayersKeys.ico"
  Delete "$INSTDIR\Desinstaller.exe"
  RMDir "$INSTDIR"

  Delete "$COMMONFILES64\VST3\Layers Keys.vst3\Contents\x86_64-win\Layers Keys.vst3"
  RMDir "$COMMONFILES64\VST3\Layers Keys.vst3\Contents\x86_64-win"
  RMDir "$COMMONFILES64\VST3\Layers Keys.vst3\Contents"
  RMDir "$COMMONFILES64\VST3\Layers Keys.vst3"

  Delete "$SMPROGRAMS\Layers Keys\Layers Keys.lnk"
  Delete "$SMPROGRAMS\Layers Keys\Désinstaller Layers Keys.lnk"
  RMDir "$SMPROGRAMS\Layers Keys"
  Delete "$DESKTOP\Layers Keys.lnk"

  DeleteRegKey HKLM "${UNKEY}"
  DeleteRegKey HKLM "Software\JB Praise\Layers Keys"
  DeleteRegKey /ifempty HKLM "Software\JB Praise"

  ; réglages, sons et presets : jamais effacés sans demander (la réponse par défaut est « Non »)
  SetShellVarContext current
  IfFileExists "$APPDATA\LayersKeys\*.*" 0 fin
  MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(T_UNDATA)" /SD IDNO IDNO fin
  RMDir /r "$APPDATA\LayersKeys"
  fin:
SectionEnd
