@echo off
setlocal EnableExtensions
rem Compatibility test: loads a WebMap DLL and this FakeMissile DLL into the SW_MultiSync host code
rem (tests\integration\test_fakemissile.cpp includes CORE_ROOT\src\hook\pluginhost.h), then runs the config and
rem IPC checks through the real swhook.dll built from CORE_ROOT\src\hook\dllmain.cpp
rem (tests\integration\test_fakemissile_ipc.cpp, IPC on 127.0.0.1:28440). It needs a SW_MultiSync
rem checkout, so it is kept apart from test.bat, which runs without one.
rem usage: tests\integration\run.bat [CORE_ROOT] [WEBMAP_DLL]
rem   CORE_ROOT   the SW_MultiSync checkout (its src\ folder is used). If omitted, the environment variable CORE_ROOT is used.
rem   WEBMAP_DLL  the WebMap DLL to load (build\plugins\webmap.dll of an SW_MultiSync-WebMap checkout). If omitted,
rem               the environment variable WEBMAP_DLL is used.
for %%I in ("%~dp0..\..") do set "ROOT=%%~fI\"
set "OUT=%ROOT%build\integration"
if not "%~1"=="" set "CORE_ROOT=%~1"
if "%CORE_ROOT%"=="" goto :need_core
if not exist "%CORE_ROOT%\src\hook\pluginhost.h" goto :bad_core
set "WEBMAP=%WEBMAP_DLL%"
if not "%~2"=="" set "WEBMAP=%~2"
if "%WEBMAP%"=="" goto :need_webmap
if not exist "%WEBMAP%" goto :need_webmap
set "FM_DLL=%ROOT%build\plugins\fakemissile.dll"

rem The host side (CORE_ROOT) and the FakeMissile DLL must use the same SDK headers. The DLL uses vendor\multisync,
rem so the copies must have the same git blob IDs as the checkout. Blob IDs ignore CRLF in a working tree.
rem A mismatch stops the run.
call :same_blob src/pluginapi/swplugin.h vendor/multisync/swplugin.h || goto :drift
call :same_blob src/pluginapi/swplugin_gui.h vendor/multisync/swplugin_gui.h || goto :drift
call :same_blob src/common/json.h vendor/multisync/json.h || goto :drift

rem Build the FakeMissile DLL first, so that the test never runs against an old file.
call "%ROOT%build.bat"
if errorlevel 1 goto :fail

set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" set "VS=C:\Program Files\Microsoft Visual Studio\2022\Community"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 goto :no_vs
if not exist "%OUT%" mkdir "%OUT%"
set "CL_OPT=/nologo /std:c++17 /O2 /EHsc /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS"


rem The host header comes from CORE_ROOT (first on the include path). fake_orders_api.h is the vendor copy and
rem finds swplugin.h through the same path, so this unit has only one version of each header.
echo === test_fakemissile: WebMap and FakeMissile through the SW_MultiSync host ===
cl %CL_OPT% /I "%CORE_ROOT%\src" /I "%CORE_ROOT%\src\pluginapi" /I "%ROOT%vendor\webmap" /Fe:"%OUT%\test_fakemissile.exe" /Fo:"%OUT%\\" "%ROOT%tests\integration\test_fakemissile.cpp" /link ws2_32.lib
if errorlevel 1 goto :fail
"%OUT%\test_fakemissile.exe" "%WEBMAP%" "%FM_DLL%" "%OUT%\fakemissile-test.ini"
rem A crash gives a negative exit code, which "if errorlevel 1" would miss.
if %errorlevel% neq 0 goto :fail

echo === test_fakemissile_ipc: config and IPC through the real swhook.dll ===
set "IPC_PORT=28440"
set "CASE=%OUT%\fakemissile-ipc"
cl %CL_OPT% /c /Fo:"%OUT%\dllmain.obj" "%CORE_ROOT%\src\hook\dllmain.cpp"
if %errorlevel% neq 0 goto :fail
link /NOLOGO /DLL /OUT:"%OUT%\swhook.dll" /IMPLIB:"%OUT%\swhook.lib" "%OUT%\dllmain.obj" kernel32.lib user32.lib ws2_32.lib ole32.lib
if %errorlevel% neq 0 goto :fail
cl %CL_OPT% /I "%CORE_ROOT%\src" /Fe:"%OUT%\test_fakemissile_ipc.exe" /Fo:"%OUT%\\" "%ROOT%tests\integration\test_fakemissile_ipc.cpp" /link ws2_32.lib
if %errorlevel% neq 0 goto :fail
rem A fresh case folder each run: the real host, both plug-in DLLs, and a swhook.ini that uses only the test port.
if exist "%CASE%" rmdir /s /q "%CASE%"
mkdir "%CASE%\plugins"
if %errorlevel% neq 0 goto :fail
copy /y "%OUT%\swhook.dll" "%CASE%\swhook.dll" >nul
if %errorlevel% neq 0 goto :fail
copy /y "%WEBMAP%" "%CASE%\plugins\webmap.dll" >nul
if %errorlevel% neq 0 goto :fail
copy /y "%FM_DLL%" "%CASE%\plugins\fakemissile.dll" >nul
if %errorlevel% neq 0 goto :fail
> "%CASE%\swhook.ini" echo ipcPort=%IPC_PORT%
>> "%CASE%\swhook.ini" echo pluginsEnabled=1
>> "%CASE%\swhook.ini" echo capture=0
>> "%CASE%\swhook.ini" echo log=0
"%OUT%\test_fakemissile_ipc.exe" "%CASE%\swhook.dll" %IPC_PORT% "%CASE%"
rem A crash gives a negative exit code, which "if errorlevel 1" would miss.
if %errorlevel% neq 0 goto :fail

echo === integration: all passed ===
exit /b 0

:need_webmap
echo WEBMAP_DLL is not set or not found: "%WEBMAP%". Build SW_MultiSync-WebMap and give its build\plugins\webmap.dll
echo as the second argument, or set the environment variable WEBMAP_DLL.
exit /b 2

:need_core
echo CORE_ROOT is not set. Give the SW_MultiSync checkout as the first argument, or set the environment variable CORE_ROOT.
exit /b 2

:bad_core
echo CORE_ROOT has no src\hook\pluginhost.h: "%CORE_ROOT%"
exit /b 2

:drift
echo vendor\multisync does not match CORE_ROOT\src (git blob IDs differ, or git failed). Update the copies and SOURCE.md first.
exit /b 1

:same_blob
rem %1 = path in CORE_ROOT, %2 = path in this repository. Exit code 0 when both git blob IDs are equal.
set "HA="
set "HB="
for /f "usebackq delims=" %%H in (`git -C "%CORE_ROOT%" hash-object --path="%~1" "%CORE_ROOT%\%~1" 2^>nul`) do set "HA=%%H"
for /f "usebackq delims=" %%H in (`git -C "%ROOT:~0,-1%" hash-object --path="%~2" "%ROOT%%~2" 2^>nul`) do set "HB=%%H"
if "%HA%"=="" exit /b 1
if "%HA%"=="%HB%" exit /b 0
echo   %~1: CORE %HA% / vendor %HB%
exit /b 1

:no_vs
echo vcvars64.bat not found under BuildTools or 2022 Community.
:fail
echo === integration: FAILED ===
exit /b 1
