@echo off
rem ===========================================================================
rem  build.bat  -  compiles Imposevel.cpp with MSVC + the EasyX library.
rem
rem  Requirements (already installed on the course laptop):
rem    * Visual Studio 2022 / 2026 with the "Desktop development with C++"
rem      workload  (we use cl.exe)
rem    * EasyX for Visual Studio     (graphics.h + EasyXw.lib)
rem
rem  Double-click this file, or run it from a "Developer Command Prompt".
rem  Result: Imposevel.exe next to the .cpp  (GUI app, no console window)
rem ===========================================================================
setlocal

set "SRC=%~dp0Imposevel.cpp"
set "OUT=%~dp0Imposevel.exe"

rem ---- 1. find the Visual Studio environment -------------------------------
set "VCVARS="
for %%P in (
    "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\18\Professional\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
) do (
    if not defined VCVARS if exist %%P set "VCVARS=%%~P"
)

if not defined VCVARS (
    echo [ERROR] Could not find vcvars64.bat.
    echo         Install Visual Studio with "Desktop development with C++".
    pause
    exit /b 1
)
echo Using: %VCVARS%
call "%VCVARS%" >nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    pause
    exit /b 1
)

rem ---- 2. find the EasyX include / lib folders ------------------------------
rem EasyX installs itself into <VS>\VC\Auxiliary\VS\{include,lib\<arch>}
set "VSROOT=%VCToolsInstallDir%..\..\.."
set "EASYXINC=%VSROOT%\Auxiliary\VS\include"
set "EASYXLIB=%VSROOT%\Auxiliary\VS\lib\x64"

if not exist "%EASYXINC%\graphics.h" (
    echo [ERROR] EasyX not found at:
    echo         %EASYXINC%\graphics.h
    echo         Install EasyX for Visual Studio, then run this again.
    pause
    exit /b 1
)
if not exist "%EASYXLIB%\EasyXw.lib" (
    echo [ERROR] EasyXw.lib not found at:
    echo         %EASYXLIB%\EasyXw.lib
    pause
    exit /b 1
)

echo EasyX include : %EASYXINC%
echo EasyX lib     : %EASYXLIB%
echo.

rem ---- 3. compile ----------------------------------------------------------
rem  /DUNICODE /D_UNICODE  -> TCHAR based EasyX (EasyXw.lib)
rem  /SUBSYSTEM:WINDOWS    -> no black console window behind the game
rem  /ENTRY:mainCRTStartup -> lets us keep the normal int main()
pushd "%~dp0"
cl /nologo /W3 /O2 /EHsc /std:c++17 /DUNICODE /D_UNICODE ^
   "%SRC%" /Fe:"%OUT%" ^
   /link /LIBPATH:"%EASYXLIB%" EasyXw.lib user32.lib gdi32.lib ole32.lib shell32.lib ^
   /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup
set "RC=%ERRORLEVEL%"
popd

if not "%RC%"=="0" (
    echo.
    echo [FAILED] compile returned %RC%
    pause
    exit /b %RC%
)

echo.
echo [OK] built: %OUT%
echo      Run it, or use:  Imposevel.exe --shot 0 level1.png
echo.
endlocal
