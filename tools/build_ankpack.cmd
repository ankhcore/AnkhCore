@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
set ROOT=%~dp0..
if not exist "%ROOT%\build-pack" mkdir "%ROOT%\build-pack"
cl /nologo /O2 /std:c++20 /EHsc /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /I"%ROOT%\src" "%ROOT%\tools\ankpack_tool.cpp" /Fo:"%ROOT%\build-pack\\" /Fe:"%ROOT%\build-pack\ankpack_tool.exe" /link /SUBSYSTEM:CONSOLE
exit /b %ERRORLEVEL%
