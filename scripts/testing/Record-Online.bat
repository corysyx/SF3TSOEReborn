@echo off
rem Starts the game with the online call recorder on. It writes logs\live_calls.log.
cd /d "%~dp0..\.."
set "PY="
py -3 -c "" >nul 2>nul && set "PY=py -3"
if not defined PY (python -c "" >nul 2>nul && set "PY=python")
if not defined PY (
  echo Python is missing.
  pause
  exit /b 1
)
%PY% scripts\run.py --online_enabled=true --online_log_calls=true
echo.
if exist "logs\live_calls.log" (
  echo Saved: %cd%\logs\live_calls.log
) else (
  echo Nothing was recorded. Tell Claude.
)
pause
