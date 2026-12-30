@echo off
rem Makes the NBA Jam speed modules for the Pandory DX from your own ROM zips (choose the folder, or drop it on this file). See README.txt.
if not exist "%~dp0builder\windows.ps1" goto unpack
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0builder\windows.ps1" %*
goto end
:unpack
echo The files that belong to this one are not here. That happens when it is started from inside the zip.
echo Right-click the zip, choose "Extract All", and start this file from the folder that opens.
:end
echo.
pause
