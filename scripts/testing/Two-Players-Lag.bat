@echo off
rem Two-Players.bat with a pretend slow connection: 50 ms each way, so a ping of about 100.
cd /d "%~dp0..\.."
echo Test with lag: ping about 100.
call scripts\testing\Two-Players.bat --online_test_delay_ms=50
