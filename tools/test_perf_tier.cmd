@echo off
rem Builds and runs tests\test_perf_tier.cpp (eng_perf_tier.h: the Gaming Performance Tier ladder) with MSVC v143.
setlocal
set ROOT=%~dp0..
set PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
set OUT=%ROOT%\build-test\perf_tier
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++20 /EHsc /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX "%ROOT%\tests\test_perf_tier.cpp" /Fo:"%OUT%\\" /Fe:"%OUT%\test_perf_tier.exe" > "%OUT%\build.log" 2>&1 || (type "%OUT%\build.log" & exit /b 91)
"%OUT%\test_perf_tier.exe" || exit /b 1
exit /b 0
