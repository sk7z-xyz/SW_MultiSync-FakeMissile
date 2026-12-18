@echo off
setlocal EnableExtensions
rem Product tests for FakeMissile alone: the screen test (test_fakemissile_gui) and the server/screen version
rem check (test_plugin_versions), both run on build\plugins\fakemissile.dll. Exit code 0 only if both pass.
rem The cross-checks against the SW_MultiSync host and WebMap are in tests\integration\run.bat.
set "ROOT=%~dp0"
set "OUT=%ROOT%build"
set "TESTOUT=%OUT%\tests"
set "DLL=%OUT%\plugins\fakemissile.dll"
set "FAIL=0"

rem Build the DLL first, so that the tests never run against an old file.
call "%ROOT%build.bat"
if errorlevel 1 goto :fail

set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" set "VS=C:\Program Files\Microsoft Visual Studio\2022\Community"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%I"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 goto :no_vs
if not exist "%TESTOUT%" mkdir "%TESTOUT%"
set "CL_OPT=/nologo /std:c++17 /O2 /EHsc /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS"

echo === test_plugin_versions: server and screen versions ===
cl %CL_OPT% /I "%ROOT%vendor\multisync" /Fe:"%TESTOUT%\test_plugin_versions.exe" /Fo:"%TESTOUT%\\" "%ROOT%tests\test_plugin_versions.cpp"
if errorlevel 1 goto :fail
"%TESTOUT%\test_plugin_versions.exe" "%DLL%"
if %errorlevel% neq 0 set "FAIL=1"

echo === test_fakemissile_gui: screen state, layout and operations ===
cl %CL_OPT% /I "%ROOT%src" /I "%ROOT%vendor\multisync" /I "%ROOT%vendor\multisync\test" /Fe:"%TESTOUT%\test_fakemissile_gui.exe" /Fo:"%TESTOUT%\\" "%ROOT%tests\test_fakemissile_gui.cpp" /link kernel32.lib user32.lib gdi32.lib comctl32.lib
if errorlevel 1 goto :fail
"%TESTOUT%\test_fakemissile_gui.exe" "%DLL%"
if %errorlevel% neq 0 set "FAIL=1"

if "%FAIL%"=="1" goto :fail
echo === test.bat: all passed ===
exit /b 0

:no_vs
echo vcvars64.bat not found under BuildTools or 2022 Community.
:fail
echo === test.bat: FAILED ===
exit /b 1
