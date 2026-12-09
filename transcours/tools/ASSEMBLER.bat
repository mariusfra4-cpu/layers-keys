@echo off
title Transcours - assemblage de la version hors ligne
cd /d "%~dp0"
echo.
echo  Assemblage de Transcours (version hors ligne)
echo  ----------------------------------------------
for %%i in (1 2 3 4 5 6) do (
  if not exist "Transcours-HorsLigne.part%%i" (
    echo  Il manque le fichier Transcours-HorsLigne.part%%i
    echo  Mets les 6 morceaux et ce fichier dans le meme dossier, puis relance.
    pause
    exit /b 1
  )
)
echo  1/3 Rassemblement des 6 morceaux...
copy /b "Transcours-HorsLigne.part1"+"Transcours-HorsLigne.part2"+"Transcours-HorsLigne.part3"+"Transcours-HorsLigne.part4"+"Transcours-HorsLigne.part5"+"Transcours-HorsLigne.part6" "Transcours-HorsLigne.zip" >nul
if errorlevel 1 (
  echo  Echec : verifie qu il reste au moins 6 Go libres sur le disque.
  pause
  exit /b 1
)
echo  2/3 Decompression (quelques minutes, ne ferme pas cette fenetre)...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $d=Join-Path $env:LOCALAPPDATA 'Programs'; New-Item -ItemType Directory -Force -Path $d | Out-Null; $p=Join-Path $d 'transcours\python'; if (Test-Path $p) { Remove-Item -Recurse -Force $p }; Expand-Archive -LiteralPath '%~dp0Transcours-HorsLigne.zip' -DestinationPath $d -Force"
if errorlevel 1 (
  echo  Echec de la decompression : un morceau est peut-etre incomplet. Retelecharge-le.
  pause
  exit /b 1
)
del "Transcours-HorsLigne.zip"
echo  3/3 Installation...
call "%LOCALAPPDATA%\Programs\transcours\INSTALLER.bat"
