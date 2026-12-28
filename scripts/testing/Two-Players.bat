@echo off
rem Starts two copies of the game on this PC, as Player 1 and Player 2, to test online play without the internet.
cd /d "%~dp0..\.."
set "PY="
py -3 -c "" >nul 2>nul && set "PY=py -3"
if not defined PY (python -c "" >nul 2>nul && set "PY=python")
if not defined PY (
  echo Python is missing.
  pause
  exit /b 1
)
if not exist "sf3tsoereborn.exe" (
  echo The game is not built yet. Run Setup.bat first.
  pause
  exit /b 1
)
if exist "sessions" rd /s /q "sessions"
set "ONLINE=--online_enabled=true --online_log_calls=true %*"
echo Starting Player 1...
start "Player 1" /min %PY% scripts\run.py %ONLINE% --online_player=1 --user_data_root=data-player1
timeout /t 5 /nobreak >nul
echo Starting Player 2...
start "Player 2" /min %PY% scripts\run.py %ONLINE% --online_player=2 --user_data_root=data-player2
echo.
echo Two game windows open: Player 1 and Player 2.
echo The controller moves whichever window you clicked last.
echo.
echo Player 1: Player Match, then create a match.
echo Player 2: Player Match, then search for a match and join it.
echo.
echo When you are done, close both games and tell Claude what happened.
pause
