@echo off
rem Makes the NBA Jam speed modules for the Pandory DX from your own ROM zips (choose the folder, or drop it on this file). See README.txt.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0builder\windows.ps1" %*
echo.
pause
