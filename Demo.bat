@echo off
rem Plays staged fights by itself, to record them. Only for this start of the game: your own settings, moves and colours stay as they are.
cd /d "%~dp0"
title Ultra Street Fighter 3 Third Strike Online ^(fan project^) - demo
if not exist "%~dp0sf3tsoereborn.exe" (
  echo The game isn't here yet. Run Setup.bat first.
  pause
  exit /b 1
)
:menu
cls
echo.
echo   Which scene?
echo.
echo   1. Ken parries Chun-Li's super and wins with his own
echo   2. Ryu: Dive Flip grab over a Hadoken
echo   3. Ken: Dive Flip grab over a Hadoken
echo   4. Sean: Dive Flip grab over a Hadoken
echo   5. Ken: parry into Shin Shoryuken
echo   6. Sean: parry into Shin Shoryuken
echo   7. Akuma: parry into Shin Shoryuken
echo   8. Sean: parry into his new Shin Dragon Smash
echo.
echo   When the game is open: Multiplayer, Local Match. The rest goes by itself.
echo.
set "SF3_DEMO_SCENE="
choice /c 12345678 /n /m "Press 1 to 8: "
set "SF3_DEMO_SCENE=%errorlevel%"
if "%SF3_DEMO_SCENE%"=="0" exit /b
echo.
echo   Close the game to pick another scene.
"%~dp0sf3tsoereborn.exe"
goto menu
