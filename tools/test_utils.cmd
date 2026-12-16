@echo off
rem Builds and runs tests\test_utils.cpp (the 3.1 utility engines) with MSVC v143. Works only in %%TEMP%%; no elevation needed.
setlocal
set ROOT=%~dp0..
set PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
set OUT=%ROOT%\build-test\utils
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++20 /EHsc /bigobj /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /I"%ROOT%\src" /FI"%ROOT%\tools\msvc_shim.h" "%ROOT%\tests\test_utils.cpp" /Fo:"%OUT%\\" /Fe:"%OUT%\test_utils.exe" /link user32.lib shell32.lib ole32.lib advapi32.lib wtsapi32.lib bcrypt.lib shlwapi.lib > "%OUT%\build.log" 2>&1 || (type "%OUT%\build.log" & exit /b 91)
findstr /C:"warning C" "%OUT%\build.log" | findstr /C:"src\util" /C:"test_utils"
"%OUT%\test_utils.exe" || exit /b 1
exit /b 0
