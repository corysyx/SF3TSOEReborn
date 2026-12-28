@echo off
rem Starts the game with online play on. In the game, press Esc and open the Online tab.
cd /d "%~dp0"
set "PY="
py -3 -c "" >nul 2>nul && set "PY=py -3"
if not defined PY (python -c "" >nul 2>nul && set "PY=python")
if not defined PY (
  echo Python is missing.
  pause
  exit /b 1
)
%PY% scripts\run.py --online_enabled=true --online_log_calls=true
if errorlevel 1 pause
