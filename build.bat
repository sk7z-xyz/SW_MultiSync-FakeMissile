@echo off
setlocal EnableExtensions
rem Builds build\plugins\fakemissile.dll from this repository alone. Headers come from vendor\ (see
rem vendor\multisync\SOURCE.md and vendor\webmap\SOURCE.md); no SW_MultiSync checkout is needed.
set "ROOT=%~dp0"
set "OUT=%ROOT%build"
set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" set "VS=C:\Program Files\Microsoft Visual Studio\2022\Community"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%I"
rem vcvars64 tries vswhere.exe (not on PATH here) before its fixed-path fallback; hide that noise.
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 goto :no_vs
if not exist "%OUT%\plugins" mkdir "%OUT%\plugins"
if not exist "%OUT%\obj" mkdir "%OUT%\obj"

echo === plugins\fakemissile.dll ===
cl /nologo /std:c++17 /O2 /LD /EHsc /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DSWPLUGIN_BUILD_DLL /DSWPLUGIN_GUI_BUILD_DLL ^
   /I "%ROOT%vendor\multisync" /I "%ROOT%vendor\webmap" ^
   /Fe:"%OUT%\plugins\fakemissile.dll" /Fo:"%OUT%\obj\\" ^
   "%ROOT%src\fakemissile.cpp" "%ROOT%src\fakemissile_gui.cpp" ^
   /link /IMPLIB:"%OUT%\obj\fakemissile.lib" kernel32.lib user32.lib gdi32.lib comctl32.lib
if errorlevel 1 goto :fail

echo === done: %OUT%\plugins\fakemissile.dll ===
exit /b 0

:no_vs
echo vcvars64.bat not found under BuildTools or 2022 Community. Install the MSVC x64 build tools.
exit /b 1

:fail
echo build failed
exit /b 1
