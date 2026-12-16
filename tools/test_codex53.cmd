@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
if not exist build-test\context-checks mkdir build-test\context-checks
set OUT=build-test\context-checks
set OPTS=/nologo /std:c++20 /EHsc /O2 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /Itools /Isrc /FImsvc_shim.h
cl %OPTS% tests\test_context53.cpp /Fo:%OUT%\context.obj /Fe:%OUT%\context.exe /link user32.lib shell32.lib ole32.lib advapi32.lib || exit /b 1
%OUT%\context.exe || exit /b 1
cl %OPTS% tests\bench_warm_open.cpp /Fo:%OUT%\warm.obj /Fe:%OUT%\warm.exe || exit /b 1
python tools\test_report_soak.py || exit /b 1
powershell.exe -NoProfile -File tools\test_measure_roadmap.ps1 || exit /b 1
echo Codex profile and sampler checks passed
