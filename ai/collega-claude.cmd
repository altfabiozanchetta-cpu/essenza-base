@echo off
rem Collega Essenza Base a Claude Desktop (dal menu Start). Mostra cosa ha fatto e aspetta un tasto.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0configura-claude.ps1"
echo.
pause
