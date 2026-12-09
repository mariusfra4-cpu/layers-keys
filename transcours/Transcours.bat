@echo off
cd /d "%~dp0"
if not exist ".venv\Scripts\pythonw.exe" (
  echo Transcours n est pas encore installe. Lance d abord INSTALLER.bat
  pause
  exit /b 1
)
start "" ".venv\Scripts\pythonw.exe" -m transcours
