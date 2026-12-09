@echo off
cd /d "%~dp0"
if exist "python\pythonw.exe" (
  start "" "python\pythonw.exe" "%~dp0lancer.pyw"
  exit /b 0
)
if exist ".venv\Scripts\pythonw.exe" (
  start "" ".venv\Scripts\pythonw.exe" "%~dp0lancer.pyw"
  exit /b 0
)
echo Transcours n est pas encore installe. Lance d abord INSTALLER.bat
pause
