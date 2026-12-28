@echo off
rem Makes sharper menu pictures from your own game files, with AI on this PC's graphics card. Only needed once.
cd /d "%~dp0"
set "PY="
py -3 -c "" >nul 2>nul && set "PY=py -3"
if not defined PY (python -c "" >nul 2>nul && set "PY=python")
if not defined PY (
  echo Python is missing.
  pause
  exit /b 1
)
echo Close the game first if it is running.
echo.
%PY% scripts\hd_menus.py %*
echo.
pause
