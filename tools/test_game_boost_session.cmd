@echo off
setlocal
set ROOT=%~dp0..
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
set OUT=%ROOT%\build-test\game_boost_session
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /std:c++20 /EHsc /W3 /utf-8 /I"%ROOT%\src" "%ROOT%\tests\test_game_boost_session.cpp" /Fo:"%OUT%\\" /Fe:"%OUT%\test_game_boost_session.exe" > "%OUT%\build.log" 2>&1 || (type "%OUT%\build.log" & exit /b 91)
"%OUT%\test_game_boost_session.exe" || exit /b 1
exit /b 0
