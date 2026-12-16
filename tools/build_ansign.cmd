@echo off
rem Builds the owner's update signer (tools\ansign.cpp).
setlocal
set ROOT=%~dp0..
set PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
set OUT=%ROOT%\build-sign
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++20 /EHsc /O2 /MT /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX "%ROOT%\tools\ansign.cpp" /Fo:"%OUT%\\" /Fe:"%OUT%\ansign.exe" > "%OUT%\build.log" 2>&1 || (type "%OUT%\build.log" & exit /b 91)
echo ANSIGN_EXIT=0
