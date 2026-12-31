; Installateur Layers Keys - By JB Praise - NSIS (Modern UI 2) - fichier UTF-8 avec BOM
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"

!define APPNAME "JB Layer"
!define APPVER "1.0.2"
!define PUBLISHER "JB Praise"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LayersKeys"
!define OLDUNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LayersKeys"

!ifndef PAYLOAD
  !define PAYLOAD "payload"
!endif

Name "${APPNAME}"
OutFile "JB-Layer-Setup-${APPVER}.exe"
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\Layers Keys"
InstallDirRegKey HKLM "Software\JB Praise\Layers Keys" "InstallDir"
BrandingText "By JB Praise - for church musician"
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "1.0.2.0"
VIAddVersionKey /LANG=1036 "ProductName" "JB Layer"
VIAddVersionKey /LANG=1036 "CompanyName" "JB Praise"
VIAddVersionKey /LANG=1036 "FileDescription" "Installateur de JB Layer"
VIAddVersionKey /LANG=1036 "FileVersion" "1.0.2"
VIAddVersionKey /LANG=1036 "ProductVersion" "1.0.2"
VIAddVersionKey /LANG=1036 "LegalCopyright" "© JB Praise"
VIAddVersionKey /LANG=1036 "OriginalFilename" "JB-Layer-Setup-1.0.2.exe"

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
!define MUI_LANGDLL_WINDOWTITLE "JB Layer ${APPVER}"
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
!define MUI_FINISHPAGE_TEXT_LARGE
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "$(T_RUN)"
!define MUI_FINISHPAGE_RUN_FUNCTION LancerAppli

!insertmacro MUI_PAGE_WELCOME
!define MUI_LICENSEPAGE_RADIOBUTTONS
!insertmacro MUI_PAGE_LICENSE "$(T_LICFILE)"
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

; contrat de licence (à accepter pour continuer)
LicenseLangString T_LICFILE ${LANG_FRENCH} "licence_fr.txt"
LicenseLangString T_LICFILE ${LANG_ENGLISH} "licence_en.txt"
LicenseLangString T_LICFILE ${LANG_SPANISH} "licence_es.txt"
LicenseLangString T_LICFILE ${LANG_PORTUGUESEBR} "licence_pt.txt"

; ---------------------------------------------------------------- textes (français, anglais, espagnol, portugais)
LangString T_WELCOME ${LANG_FRENCH} "Bienvenue dans JB Layer"
LangString T_WELCOME ${LANG_ENGLISH} "Welcome to JB Layer"
LangString T_WELCOME ${LANG_SPANISH} "Bienvenido a JB Layer"
LangString T_WELCOME ${LANG_PORTUGUESEBR} "Bem-vindo ao JB Layer"

LangString T_WELCOME_TEXT ${LANG_FRENCH} "JB Layer est l'instrument de scène pensé pour les musiciens d'église, et pour tous les musiciens qui jouent en live : concerts, mariages, événements, studio.$\r$\n$\r$\n•  8 couches de sons, chacune avec ses propres réglages$\r$\n•  Accords reconnus et affichés en direct$\r$\n•  Presets prêts pour chaque moment du culte$\r$\n•  Logiciel autonome et plugin VST3$\r$\n$\r$\nVous êtes chez vous : branchez votre clavier, choisissez vos sons, jouez.$\r$\n$\r$\nLayers Keys est déjà installé ? Il sera mis à jour automatiquement : vos sons, vos presets et vos réglages sont conservés."
LangString T_WELCOME_TEXT ${LANG_ENGLISH} "JB Layer is the stage instrument designed for church musicians, and for every musician who plays live: concerts, weddings, events, studio.$\r$\n$\r$\n•  8 sound layers, each with its own settings$\r$\n•  Chords recognized and shown live$\r$\n•  Presets ready for every moment of the service$\r$\n•  Standalone app and VST3 plugin$\r$\n$\r$\nYou are at home: plug in your keyboard, choose your sounds, play.$\r$\n$\r$\nLayers Keys already installed? It will be updated automatically: your sounds, presets and settings are kept."
LangString T_WELCOME_TEXT ${LANG_SPANISH} "JB Layer es el instrumento de escenario pensado para los músicos de iglesia, y para todos los músicos que tocan en directo: conciertos, bodas, eventos, estudio.$\r$\n$\r$\n•  8 capas de sonido, cada una con sus propios ajustes$\r$\n•  Acordes reconocidos y mostrados en directo$\r$\n•  Presets listos para cada momento del culto$\r$\n•  Programa autónomo y plugin VST3$\r$\n$\r$\nEstás en casa: conecta tu teclado, elige tus sonidos, toca.$\r$\n$\r$\n¿Layers Keys ya está instalado? Se actualizará automáticamente: tus sonidos, presets y ajustes se conservan."
LangString T_WELCOME_TEXT ${LANG_PORTUGUESEBR} "O JB Layer é o instrumento de palco pensado para os músicos de igreja, e para todos os músicos que tocam ao vivo: shows, casamentos, eventos, estúdio.$\r$\n$\r$\n•  8 camadas de som, cada uma com os seus próprios ajustes$\r$\n•  Acordes reconhecidos e mostrados ao vivo$\r$\n•  Presets prontos para cada momento do culto$\r$\n•  Programa autônomo e plugin VST3$\r$\n$\r$\nVocê está em casa: ligue o seu teclado, escolha os seus sons, toque.$\r$\n$\r$\nO Layers Keys já está instalado? Ele será atualizado automaticamente: os seus sons, presets e ajustes são mantidos."

LangString T_FINISH ${LANG_FRENCH} "JB Layer est prêt"
LangString T_FINISH ${LANG_ENGLISH} "JB Layer is ready"
LangString T_FINISH ${LANG_SPANISH} "JB Layer está listo"
LangString T_FINISH ${LANG_PORTUGUESEBR} "O JB Layer está pronto"

LangString T_FINISH_TEXT ${LANG_FRENCH} "L'installation est terminée. Merci de faire confiance à JB Layer, au culte comme sur scène.$\r$\n$\r$\n•  Branchez votre clavier MIDI avant de lancer le logiciel$\r$\n•  Chargez vos sons dans les couches et enregistrez vos presets$\r$\n•  Guide et vidéos : sur la page JB Praise$\r$\n$\r$\nQue Dieu bénisse votre service. · JB Praise"
LangString T_FINISH_TEXT ${LANG_ENGLISH} "Installation is complete. Thank you for trusting JB Layer, in worship as on stage.$\r$\n$\r$\n•  Plug in your MIDI keyboard before launching the app$\r$\n•  Load your sounds into the layers and save your presets$\r$\n•  Guide and videos: on the JB Praise page$\r$\n$\r$\nGod bless your ministry. · JB Praise"
LangString T_FINISH_TEXT ${LANG_SPANISH} "La instalación ha terminado. Gracias por confiar en JB Layer, en el culto como en el escenario.$\r$\n$\r$\n•  Conecta tu teclado MIDI antes de abrir el programa$\r$\n•  Carga tus sonidos en las capas y guarda tus presets$\r$\n•  Guía y vídeos: en la página de JB Praise$\r$\n$\r$\nQue Dios bendiga tu servicio. · JB Praise"
LangString T_FINISH_TEXT ${LANG_PORTUGUESEBR} "A instalação terminou. Obrigado por confiar no JB Layer, no culto como no palco.$\r$\n$\r$\n•  Ligue o seu teclado MIDI antes de abrir o programa$\r$\n•  Carregue os seus sons nas camadas e salve os seus presets$\r$\n•  Guia e vídeos: na página da JB Praise$\r$\n$\r$\nQue Deus abençoe o seu ministério. · JB Praise"

LangString T_RUN ${LANG_FRENCH} "Lancer JB Layer"
LangString T_RUN ${LANG_ENGLISH} "Launch JB Layer"
LangString T_RUN ${LANG_SPANISH} "Abrir JB Layer"
LangString T_RUN ${LANG_PORTUGUESEBR} "Abrir o JB Layer"

LangString T_UNWELCOME ${LANG_FRENCH} "Désinstaller JB Layer"
LangString T_UNWELCOME ${LANG_ENGLISH} "Uninstall JB Layer"
LangString T_UNWELCOME ${LANG_SPANISH} "Desinstalar JB Layer"
LangString T_UNWELCOME ${LANG_PORTUGUESEBR} "Desinstalar o JB Layer"

LangString T_UNWELCOME_TEXT ${LANG_FRENCH} "Cet assistant va retirer JB Layer et son plugin VST3 de votre ordinateur.$\r$\n$\r$\nVos sons, presets et projets ne sont pas effacés sans votre accord."
LangString T_UNWELCOME_TEXT ${LANG_ENGLISH} "This wizard will remove JB Layer and its VST3 plugin from your computer.$\r$\n$\r$\nYour sounds, presets and projects are never deleted without your consent."
LangString T_UNWELCOME_TEXT ${LANG_SPANISH} "Este asistente quitará JB Layer y su plugin VST3 de tu ordenador.$\r$\n$\r$\nTus sonidos, presets y proyectos no se borran sin tu permiso."
LangString T_UNWELCOME_TEXT ${LANG_PORTUGUESEBR} "Este assistente vai remover o JB Layer e o seu plugin VST3 do seu computador.$\r$\n$\r$\nOs seus sons, presets e projetos não são apagados sem a sua autorização."

LangString T_UNDATA ${LANG_FRENCH} "Voulez-vous aussi effacer vos réglages, sons et presets JB Layer ?$\r$\n$\r$\nDossier : $APPDATA\LayersKeys$\r$\n$\r$\nChoisissez « Non » pour les conserver (recommandé si vous comptez réinstaller)."
LangString T_UNDATA ${LANG_ENGLISH} "Do you also want to delete your JB Layer settings, sounds and presets?$\r$\n$\r$\nFolder: $APPDATA\LayersKeys$\r$\n$\r$\nChoose “No” to keep them (recommended if you plan to reinstall)."
LangString T_UNDATA ${LANG_SPANISH} "¿Quieres borrar también tus ajustes, sonidos y presets de JB Layer?$\r$\n$\r$\nCarpeta: $APPDATA\LayersKeys$\r$\n$\r$\nElige «No» para conservarlos (recomendado si vas a reinstalar)."
LangString T_UNDATA ${LANG_PORTUGUESEBR} "Deseja também apagar os seus ajustes, sons e presets do JB Layer?$\r$\n$\r$\nPasta: $APPDATA\LayersKeys$\r$\n$\r$\nEscolha «Não» para mantê-los (recomendado se for reinstalar)."

LangString SEC_VST ${LANG_FRENCH} "Plugin VST3 (Ableton Live et autres)"
LangString SEC_VST ${LANG_ENGLISH} "VST3 plugin (Ableton Live and others)"
LangString SEC_VST ${LANG_SPANISH} "Plugin VST3 (Ableton Live y otros)"
LangString SEC_VST ${LANG_PORTUGUESEBR} "Plugin VST3 (Ableton Live e outros)"

LangString DESC_APP ${LANG_FRENCH} "Le logiciel JB Layer (obligatoire)."
LangString DESC_APP ${LANG_ENGLISH} "The JB Layer application (required)."
LangString DESC_APP ${LANG_SPANISH} "El programa JB Layer (obligatorio)."
LangString DESC_APP ${LANG_PORTUGUESEBR} "O programa JB Layer (obrigatório)."
LangString DESC_VST ${LANG_FRENCH} "Le plugin VST3 pour Ableton Live et les autres logiciels de musique. Installé dans C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_ENGLISH} "The VST3 plugin for Ableton Live and other music software. Installed in C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_SPANISH} "El plugin VST3 para Ableton Live y otros programas de música. Se instala en C:\Program Files\Common Files\VST3."
LangString DESC_VST ${LANG_PORTUGUESEBR} "O plugin VST3 para Ableton Live e outros programas de música. Instalado em C:\Program Files\Common Files\VST3."

; page « dossier de sons »
LangString S_TITLE ${LANG_FRENCH} "Ton dossier de sons"
LangString S_TITLE ${LANG_ENGLISH} "Your sound folder"
LangString S_TITLE ${LANG_SPANISH} "Tu carpeta de sonidos"
LangString S_TITLE ${LANG_PORTUGUESEBR} "A sua pasta de sons"
LangString S_SUB ${LANG_FRENCH} "JB Layer analysera tes sons au premier démarrage."
LangString S_SUB ${LANG_ENGLISH} "JB Layer will scan your sounds the first time it starts."
LangString S_SUB ${LANG_SPANISH} "JB Layer analizará tus sonidos en el primer inicio."
LangString S_SUB ${LANG_PORTUGUESEBR} "O JB Layer vai analisar os seus sons na primeira abertura."
LangString S_TEXT ${LANG_FRENCH} "Où sont tes sons (SoundFonts SF2 / SF3, WAV, MP3) ?$\r$\nJB Layer analyse ce dossier et ses sous-dossiers, puis range tout seul les pianos, orgues, pads, strings… Tu les retrouves directement dans « Choisir un son », dans le logiciel et dans le plugin (VST3)."
LangString S_TEXT ${LANG_ENGLISH} "Where are your sounds (SF2 / SF3 SoundFonts, WAV, MP3)?$\r$\nJB Layer scans this folder and its subfolders, then sorts the pianos, organs, pads, strings… by itself. You find them right away in “Choose a sound”, in the app and in the plugin (VST3)."
LangString S_TEXT ${LANG_SPANISH} "¿Dónde están tus sonidos (SoundFonts SF2 / SF3, WAV, MP3)?$\r$\nJB Layer analiza esta carpeta y sus subcarpetas, y ordena solo los pianos, órganos, pads, cuerdas… Los encuentras enseguida en «Elegir un sonido», en el programa y en el plugin (VST3)."
LangString S_TEXT ${LANG_PORTUGUESEBR} "Onde estão os seus sons (SoundFonts SF2 / SF3, WAV, MP3)?$\r$\nO JB Layer analisa esta pasta e as subpastas e organiza sozinho os pianos, órgãos, pads, cordas… Encontra-os logo em «Escolher um som», no programa e no plugin (VST3)."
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

Section "JB Layer" SecApp
  SectionIn RO
  SetShellVarContext all
  DetailPrint "Fermeture de JB Layer s'il est ouvert..."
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
  ; Layers Keys devient JB Layer : les anciens raccourcis sont remplacés (sons, presets et réglages gardés)
  Delete "$SMPROGRAMS\Layers Keys\Layers Keys.lnk"
  Delete "$SMPROGRAMS\Layers Keys\Désinstaller Layers Keys.lnk"
  RMDir "$SMPROGRAMS\Layers Keys"
  CreateDirectory "$SMPROGRAMS\JB Layer"
  Delete "$SMPROGRAMS\JB Layer\JB Layer.lnk"
  CreateShortcut "$SMPROGRAMS\JB Layer\JB Layer.lnk" "$INSTDIR\LayersKeys.exe" "" "$INSTDIR\LayersKeys.ico" 0
  CreateShortcut "$SMPROGRAMS\JB Layer\Désinstaller JB Layer.lnk" "$INSTDIR\Desinstaller.exe" "" "$INSTDIR\LayersKeys.ico" 0
  CreateShortcut "$DESKTOP\JB Layer.lnk" "$INSTDIR\LayersKeys.exe" "" "$INSTDIR\LayersKeys.ico" 0

  ; « Applications installées » de Windows
  WriteRegStr HKLM "Software\JB Praise\Layers Keys" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "JB Layer"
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
  Delete "$SMPROGRAMS\JB Layer\JB Layer.lnk"
  Delete "$SMPROGRAMS\JB Layer\Désinstaller JB Layer.lnk"
  RMDir "$SMPROGRAMS\JB Layer"
  Delete "$DESKTOP\JB Layer.lnk"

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
