@echo off
rem Removes Windhawk by hand: service, processes, registry (saved first), folders renamed to .old
net session >nul 2>&1 || (powershell -NoProfile -Command "Start-Process -Verb RunAs -FilePath '%~f0'" & exit /b)
set "B=%ProgramData%\AnkhCore\Backup"
set "S=%RANDOM%%RANDOM%"
mkdir "%B%" 2>nul
reg export HKLM\SOFTWARE\Windhawk "%B%\Windhawk-registry-%S%.reg" /y /reg:64 >nul 2>&1
sc stop Windhawk >nul 2>&1
timeout /t 3 /nobreak >nul
taskkill /f /im windhawk-ui.exe >nul 2>&1
taskkill /f /im windhawk.exe >nul 2>&1
sc delete Windhawk >nul 2>&1
reg delete HKLM\SOFTWARE\Windhawk /f /reg:64 >nul 2>&1
reg delete HKLM\SOFTWARE\Windhawk /f /reg:32 >nul 2>&1
reg delete HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Windhawk /f /reg:64 >nul 2>&1
reg delete HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Windhawk /f /reg:32 >nul 2>&1
del "%ProgramData%\Microsoft\Windows\Start Menu\Programs\Windhawk.lnk" >nul 2>&1
set LEFT=0
if exist "%ProgramFiles%\Windhawk" ren "%ProgramFiles%\Windhawk" "Windhawk.old-%S%" || set LEFT=1
if exist "%ProgramData%\Windhawk" ren "%ProgramData%\Windhawk" "Windhawk.old-%S%" || set LEFT=1
if "%LEFT%"=="1" (echo Some files are still in use. Restart Windows, then run this file again.) else (echo Windhawk was removed. Restart Windows, then run AnkhCore Setup.)
pause
