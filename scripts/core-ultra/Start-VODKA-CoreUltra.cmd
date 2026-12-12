@echo off
rem Starts VODKA tuned for Intel Core Ultra laptops. Extra switches pass through,
rem e.g.  Start-VODKA-CoreUltra.cmd -BestPerformance -ApplyIntelArcSettings
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Start-VODKA-CoreUltra.ps1" %*
if errorlevel 1 pause
