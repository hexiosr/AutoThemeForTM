@echo off
rem ============================================================
rem AutoTheme - build script
rem TrafficMonitor plugin: automatic dark / light theme switching.
rem
rem Requirements:
rem   Visual Studio with "Desktop development with C++"
rem   (Windows 10/11 SDK is installed together with that workload)
rem
rem Usage:
rem   Run `build.bat` from any shell. Outputs go to .\bin\Release\x64\
rem ============================================================
setlocal

rem ---- locate Visual Studio via vswhere (fallback: common paths) ----
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VCVARS="
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSROOT=%%i"
)
if not defined VSROOT (
    for %%d in (
        "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\18\Community"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Community"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools"
        "%ProgramFiles%\Microsoft Visual Studio\2019\Community"
    ) do (
        if not defined VSROOT if exist "%%~d\VC\Auxiliary\Build\vcvars64.bat" set "VSROOT=%%~d"
    )
)
if defined VSROOT if exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
    echo [ERROR] vcvars64.bat not found.
    echo         Install Visual Studio with the "Desktop development with C++" workload,
    echo         then run this script again.
    exit /b 1
)
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1

rem ---- newest MSVC toolset under VSROOT ----
set "MSVCVER="
for /f "delims=" %%i in ('dir /b /ad /o-n "%VSROOT%\VC\Tools\MSVC"') do if not defined MSVCVER set "MSVCVER=%%i"
if not defined MSVCVER (
    echo [ERROR] MSVC toolset not found under "%VSROOT%\VC\Tools\MSVC"
    exit /b 1
)

rem ---- Windows SDK ----
set "KITROOT="
if exist "%VSROOT%\Windows Kits\10\Include" set "KITROOT=%VSROOT%\Windows Kits\10"
if not defined KITROOT if exist "%ProgramFiles%\Microsoft Visual Studio\Windows Kits\10\Include" set "KITROOT=%ProgramFiles%\Microsoft Visual Studio\Windows Kits\10"
if not defined KITROOT if exist "C:\Program Files (x86)\Windows Kits\10\Include" set "KITROOT=C:\Program Files (x86)\Windows Kits\10"
if not defined KITROOT (
    echo [ERROR] Windows SDK not found. Install Visual Studio's "Desktop development with C++" workload.
    exit /b 1
)
set "KITVER="
for /f "delims=" %%i in ('dir /b /ad /o-n "%KITROOT%\Include"') do if not defined KITVER set "KITVER=%%i"
if not defined KITVER (
    echo [ERROR] No SDK include version found under "%KITROOT%\Include"
    exit /b 1
)

set "MSVCROOT=%VSROOT%\VC\Tools\MSVC\%MSVCVER%"
set "INCLUDE=%MSVCROOT%\include;%KITROOT%\Include\%KITVER%\ucrt;%KITROOT%\Include\%KITVER%\shared;%KITROOT%\Include\%KITVER%\um"
set "LIB=%MSVCROOT%\lib\x64;%KITROOT%\Lib\%KITVER%\ucrt\x64;%KITROOT%\Lib\%KITVER%\um\x64"
set "PATH=%MSVCROOT%\bin\Hostx64\x64;%KITROOT%\bin\%KITVER%\x64;%PATH%"

set "ROOT=%~dp0"
set "OUTDIR=%ROOT%bin\Release\x64"
if not exist "%OUTDIR%" mkdir "%OUTDIR%"
cd /d "%OUTDIR%"

echo.
echo == [1/2] Build plugin DLL ==
rem /MD: share the VC++ runtime with the host process -- TrafficMonitor itself
rem imports mfc140u.dll / MSVCP140.dll / VCRUNTIME140*.dll, so it is always there.
rem /GR- drops RTTI (nothing here uses typeid); /Gy /Gw let the linker discard
rem unused sections. No exceptions are thrown in this code, but /EHsc is kept
rem because the standard library headers expect it.
cl /nologo /c /EHsc /GR- /utf-8 /std:c++17 /DUNICODE /D_UNICODE /DNDEBUG ^
    /O2 /MD /Gy /Gw /W3 ^
    /I"%ROOT%src\core" /I"%ROOT%src\net" /I"%ROOT%src\ui" /I"%ROOT%src\sdk" ^
    "%ROOT%src\core\AutoThemePlugin.cpp" ^
    "%ROOT%src\core\ThemeConfig.cpp" ^
    "%ROOT%src\core\Solar.cpp" ^
    "%ROOT%src\net\Http.cpp" ^
    "%ROOT%src\net\Util.cpp" ^
    "%ROOT%src\net\Location.cpp" ^
    "%ROOT%src\ui\OptionsDlg.cpp"
if errorlevel 1 exit /b 1

echo.
echo == [2/2] Link + check exports ==
link /nologo /DLL /OUT:AutoTheme.dll /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /INCREMENTAL:NO ^
    AutoThemePlugin.obj ThemeConfig.obj Solar.obj ^
    Http.obj Util.obj Location.obj OptionsDlg.obj ^
    winhttp.lib advapi32.lib user32.lib gdi32.lib gdiplus.lib ole32.lib shell32.lib
if errorlevel 1 exit /b 1

dumpbin /exports AutoTheme.dll | findstr /C:"TMPluginGetInstance"
if errorlevel 1 (
    echo [ERROR] Export TMPluginGetInstance not found
    exit /b 1
)

echo.
echo [OK] Build finished:
echo      %OUTDIR%\AutoTheme.dll
endlocal
