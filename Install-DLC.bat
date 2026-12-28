@echo off
rem Installs DLC you own. Finds it in Downloads, or drag a folder onto this file.
cd /d "%~dp0"
set "PY="
py -3 -c "" >nul 2>nul && set "PY=py -3"
if not defined PY (python -c "" >nul 2>nul && set "PY=python")
if not defined PY (
  echo Python is missing.
  pause
  exit /b 1
)
echo Close the game first.
echo Looking for DLC. This can take a minute...
%PY% scripts\install_dlc.py %*
echo.
pause
