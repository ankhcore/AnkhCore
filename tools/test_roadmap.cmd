@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 90
if not exist build-test\checks mkdir build-test\checks
set OPTS=/nologo /std:c++20 /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /Isrc /Itools /FImsvc_shim.h
cl %OPTS% tests\test_portable_look.cpp /Fo:build-test\checks\look.obj /Fe:build-test\checks\look.exe || exit /b 1
build-test\checks\look.exe || exit /b 1
cl %OPTS% tests\test_mod_choices.cpp /Fo:build-test\checks\mod_choices.obj /Fe:build-test\checks\mod_choices.exe /link advapi32.lib || exit /b 1
build-test\checks\mod_choices.exe || exit /b 1
cl %OPTS% tests\test_file_batch.cpp /Fo:build-test\checks\batch.obj /Fe:build-test\checks\batch.exe || exit /b 1
build-test\checks\batch.exe || exit /b 1
cl %OPTS% tests\test_look_history.cpp /Fo:build-test\checks\history.obj /Fe:build-test\checks\history.exe /link user32.lib shell32.lib ole32.lib advapi32.lib || exit /b 1
build-test\checks\history.exe || exit /b 1
cl %OPTS% tests\test_update_txn.cpp /Fo:build-test\checks\txn.obj /Fe:build-test\checks\txn.exe /link user32.lib shell32.lib ole32.lib advapi32.lib || exit /b 1
build-test\checks\txn.exe || exit /b 1
cl %OPTS% tests\test_preflight.cpp /Fo:build-test\checks\preflight.obj /Fe:build-test\checks\preflight.exe /link user32.lib shell32.lib ole32.lib advapi32.lib version.lib bcrypt.lib || exit /b 1
build-test\checks\preflight.exe || exit /b 1
cl %OPTS% tests\test_support.cpp /Fo:build-test\checks\support.obj /Fe:build-test\checks\support.exe /link user32.lib shell32.lib ole32.lib advapi32.lib version.lib bcrypt.lib || exit /b 1
build-test\checks\support.exe || exit /b 1
cl %OPTS% tests\test_antigravity_ui.cpp /Fo:build-test\checks\ui.obj /Fe:build-test\checks\ui.exe /link user32.lib gdi32.lib shell32.lib ole32.lib advapi32.lib dwmapi.lib uxtheme.lib msimg32.lib || exit /b 1
build-test\checks\ui.exe || exit /b 1
call tools\test_codex53.cmd || exit /b 1
cl %OPTS% /O2 tests\bench_anubis_local.cpp /Fo:build-test\checks\local.obj /Fe:build-test\checks\local.exe || exit /b 1
build-test\checks\local.exe || exit /b 1
node --test tools\test_browser_voice.cjs tools\test_thoth_sessions.cjs || exit /b 1
python tools\test_report_soak.py || exit /b 1
python tools\test_snapshot_package.py || exit /b 1
python tools\test_release_gate.py || exit /b 1
node tools\test_thoth_browser.cjs || exit /b 1
python tools\check_privacy.py || exit /b 1
python tools\check_release_assets.py || exit /b 1
echo Roadmap checks passed
