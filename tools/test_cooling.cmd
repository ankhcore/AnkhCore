@echo off
rem Builds and runs tests\test_cooling.cpp (anubis_cooling.h) with MSVC v143.
setlocal
set ROOT=%~dp0..
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
set OUT=%ROOT%\build-test\cooling
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++20 /EHsc /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /I"%ROOT%\src" "%ROOT%\tests\test_cooling.cpp" /Fo:"%OUT%\\" /Fe:"%OUT%\test_cooling.exe" > "%OUT%\build.log" 2>&1 || (type "%OUT%\build.log" & exit /b 91)
"%OUT%\test_cooling.exe" || exit /b 1
exit /b 0
