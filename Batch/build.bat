@echo off
rem ============================================================================
rem  TestTool build / installer script
rem
rem  Usage:
rem    build.bat                 Show the menu
rem    build.bat <no>            Build menu item <no> (e.g. build.bat 1)
rem    build.bat <no> clean      Clean the build folder first, then build
rem    build.bat 7 [no]          Build item <no> (default 1), Admin installer
rem    build.bat 8 [no]          Build item <no> (default 1), User installer
rem    I / U                    Aliases for 7 / 8
rem
rem  Build output     : <project>\build\Batch_Qt<ver>_<kit>_<config>\TestTool.exe
rem  Installer output : <project>\dist\TestTool_Setup_<Admin|User>_<version>.exe
rem ============================================================================
setlocal EnableExtensions
title TestTool Build

rem ----- Environment settings (edit here when tool locations change) ----------
rem Optional: set ISCC_EXE to a portable/custom Inno Setup 6.3+ compiler.
set "QT_ROOT=C:\Qt"
set "CMAKE_EXE=%QT_ROOT%\Tools\CMake_64\bin\cmake.exe"
set "NINJA_DIR=%QT_ROOT%\Tools\Ninja"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

for %%I in ("%~dp0..") do set "PROJECT_DIR=%%~fI"
set "BUILD_ROOT=%PROJECT_DIR%\build"
set "DIST_DIR=%PROJECT_DIR%\dist"
set "ISS_FILE=%~dp0installer\TestTool.iss"
set "ICON_FILE=%PROJECT_DIR%\assets\TBT_LOGO.ico"
rem Keep in sync with FFMPEG_ROOT in CMakeLists.txt
set "FFMPEG_BIN=%PROJECT_DIR%\Lib\FFmpeg\FFmpeg-release-7.1\msvc\ffmpeg-lgpl\bin"

rem ----- Build combinations: <no>=<Qt version> <Qt kit> <toolchain> <config> --
rem  toolchain: folder name under %QT_ROOT%\Tools for MinGW, or "msvc"
set "ITEM_1=6.10.3 mingw_64 mingw1310_64 Release"
set "ITEM_2=6.10.3 mingw_64 mingw1310_64 Debug"
set "ITEM_3=6.5.3 mingw_64 mingw1120_64 Release"
set "ITEM_4=6.5.3 mingw_64 mingw1120_64 Debug"
set "ITEM_5=6.5.3 msvc2019_64 msvc Release"
set "ITEM_6=6.5.3 msvc2019_64 msvc Debug"
set "ITEM_COUNT=6"

if not exist "%CMAKE_EXE%" (
    echo [ERROR] CMake not found: "%CMAKE_EXE%"
    pause
    exit /b 1
)

rem ----- Non-interactive mode -------------------------------------------------
set "INTERACTIVE=1"
if not "%~1"=="" (
    set "INTERACTIVE=0"
    set "SEL=%~1"
    set "PKG_ITEM=%~2"
    set "CLEAN=N"
    if /I "%~2"=="clean" set "CLEAN=Y"
    goto :run_selection
)

rem ----- Menu -----------------------------------------------------------------
:menu
cls
echo ============================================================
echo   TestTool Build Menu
echo   Project : %PROJECT_DIR%
echo ============================================================
echo   [Build]
for /L %%N in (1,1,%ITEM_COUNT%) do call :print_item %%N
echo.
echo   A. Build all installed combinations
echo.
echo   [Installer for distribution (setup .exe)]
echo   7. Create Admin package (.exe) - asks admin rights on install
echo                        installs to C:\TestTool,
echo                        installs VC++ Redistributable if missing
echo   8. Create User package (.exe) - no admin rights on install
echo                        installs to
echo                        %%LOCALAPPDATA%%\Programs\TestTool
echo                        includes runtime DLLs; no separate runtime setup
echo   Give the generated Setup EXE to the recipient, not TestTool.exe alone.
echo.
echo   0. Exit
echo ============================================================
set "SEL="
set "PKG_ITEM="
set /p "SEL=Select: "
if "%SEL%"=="" goto :menu
if "%SEL%"=="0" exit /b 0

if /I "%SEL%"=="I" goto :ask_pkg_item
if /I "%SEL%"=="U" goto :ask_pkg_item
if "%SEL%"=="7" goto :ask_pkg_item
if "%SEL%"=="8" goto :ask_pkg_item

choice /C YN /N /M "Clean build (delete build folder first)? [Y/N]: "
if errorlevel 2 (set "CLEAN=N") else (set "CLEAN=Y")
goto :run_selection

:ask_pkg_item
echo.
echo   Build to package (Release only; MSVC recommended):
for /L %%N in (1,1,%ITEM_COUNT%) do call :print_item %%N
set /p "PKG_ITEM=Select build number [1]: "

:run_selection
set "RESULT=0"
if "%SEL%"=="7" set "SEL=I"
if "%SEL%"=="8" set "SEL=U"
if /I "%SEL%"=="A" goto :build_all
if /I "%SEL%"=="I" (
    call :package admin "%PKG_ITEM%"
    goto :after_package
)
if /I "%SEL%"=="U" (
    call :package user "%PKG_ITEM%"
    goto :after_package
)

call set "ITEM=%%ITEM_%SEL%%%"
if "%ITEM%"=="" (
    echo [ERROR] Invalid selection: %SEL%
    set "RESULT=1"
    goto :finish
)
call :build %ITEM% %CLEAN%
if errorlevel 1 set "RESULT=1"
goto :finish

:after_package
if errorlevel 1 set "RESULT=1"
goto :finish

:build_all
for /L %%N in (1,1,%ITEM_COUNT%) do call :build_all_item %%N
echo.
echo ============================================================
echo   Build all summary
echo ============================================================
for /L %%N in (1,1,%ITEM_COUNT%) do call :print_summary %%N
goto :finish

:finish
echo.
if "%RESULT%"=="0" (echo ===== SUCCEEDED =====) else (echo ===== FAILED =====)
if "%INTERACTIVE%"=="0" exit /b %RESULT%
pause
goto :menu


rem ============================================================================
rem  Subroutines
rem ============================================================================

rem :print_item <no>
:print_item
call set "LINE=%%ITEM_%1%%"
for /F "tokens=1-4" %%A in ("%LINE%") do (
    if exist "%QT_ROOT%\%%A\%%B\bin\qmake.exe" (
        echo   %1. Qt %%A  %%B  [%%C]  %%D
    ) else (
        echo   %1. Qt %%A  %%B  [%%C]  %%D   ^(not installed^)
    )
)
exit /b 0

rem :build_all_item <no> - builds the item if its Qt kit is installed
:build_all_item
call set "LINE=%%ITEM_%1%%"
set "STATUS_%1=SKIPPED (not installed)"
for /F "tokens=1-2" %%A in ("%LINE%") do (
    if not exist "%QT_ROOT%\%%A\%%B\bin\qmake.exe" exit /b 0
)
call :build %LINE% %CLEAN%
if errorlevel 1 (
    set "STATUS_%1=FAILED"
    set "RESULT=1"
) else (
    set "STATUS_%1=OK"
)
exit /b 0

rem :print_summary <no>
:print_summary
call set "LINE=%%ITEM_%1%%"
call set "STATUS=%%STATUS_%1%%"
echo   %1. %LINE%  -^>  %STATUS%
exit /b 0

rem :find_vs - sets VS_DIR (no setlocal: result is returned to the caller)
:find_vs
set "VS_DIR="
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere not found. Is Visual Studio installed?
    exit /b 1
)
rem Prefer VS 2022 (MSVC 14.3x/14.4x): newer STL (VS 18, MSVC 14.5x) removed
rem stdext, which Qt 6.5.x headers still use. Fall back to the latest VS.
for /F "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -version [17.0^,18.0^) -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_DIR=%%I"
if not defined VS_DIR for /F "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_DIR=%%I"
if not defined VS_DIR (
    echo [ERROR] No Visual Studio with C++ x64 tools found.
    exit /b 1
)
echo   MSVC      : %VS_DIR%
rem vcvars looks up vswhere.exe on PATH.
for %%I in ("%VSWHERE%") do set "PATH=%%~dpI;%PATH%"
call "%VS_DIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)
exit /b 0

rem :find_iscc - sets ISCC; offers to install Inno Setup with winget if missing
:find_iscc
set "ISCC="
if defined ISCC_EXE if exist "%ISCC_EXE%" set "ISCC=%ISCC_EXE%"
for %%P in ("%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe") do (
    if not defined ISCC if exist "%%~P" set "ISCC=%%~P"
)
rem Also accept a compiler unpacked locally without installing system software.
for /D %%D in ("%BUILD_ROOT%\tools\innosetup-*") do (
    if not defined ISCC if exist "%%~fD\tools\ISCC.exe" set "ISCC=%%~fD\tools\ISCC.exe"
)
if defined ISCC exit /b 0
if defined ISCC_TRIED goto :iscc_missing
set "ISCC_TRIED=1"
echo.
echo   Inno Setup 6 (installer compiler) is not installed.
rem Never install software without asking (non-interactive mode just fails).
if "%INTERACTIVE%"=="0" goto :iscc_missing
choice /C YN /N /M "  Install Inno Setup now with winget? [Y/N]: "
if errorlevel 2 goto :iscc_missing
winget install --id JRSoftware.InnoSetup -e --accept-package-agreements --accept-source-agreements
goto :find_iscc
:iscc_missing
echo [ERROR] Inno Setup 6.3+ not found. Install it from https://jrsoftware.org/isdl.php
echo         Or set ISCC_EXE to the full path of ISCC.exe.
exit /b 1

rem :package <admin|user> <build item no>
:package
setlocal
set "PKG_MODE=%~1"
set "PKG_NO=%~2"
if "%PKG_NO%"=="" set "PKG_NO=1"
call set "ITEM=%%ITEM_%PKG_NO%%%"
if "%ITEM%"=="" (
    echo [ERROR] Invalid build number: %PKG_NO%
    goto :package_fail
)
for /F "tokens=1-4" %%A in ("%ITEM%") do (
    set "QT_VER=%%A"
    set "QT_KIT=%%B"
    set "TOOLCHAIN=%%C"
    set "CONFIG=%%D"
)
if /I not "%CONFIG%"=="Release" (
    echo [ERROR] Only Release builds can be distributed. Choose a Release item.
    goto :package_fail
)
if not exist "%ISS_FILE%" (
    echo [ERROR] Installer script not found: "%ISS_FILE%"
    goto :package_fail
)
rem Check the packaging prerequisite before spending time on a build.
call :find_iscc
if errorlevel 1 goto :package_fail
call :build %ITEM% N
if errorlevel 1 goto :package_fail

set "QT_DIR=%QT_ROOT%\%QT_VER%\%QT_KIT%"
set "BUILD_DIR=%BUILD_ROOT%\Batch_Qt%QT_VER%_%QT_KIT%_%CONFIG%"
set "STAGE_DIR=%BUILD_ROOT%\Package_%PKG_MODE%_Qt%QT_VER%_%QT_KIT%"
set "ISCC_DEFS="

echo.
echo ------------------------------------------------------------
echo   Packaging (%PKG_MODE%) : Qt %QT_VER% / %QT_KIT%
echo   Stage dir : %STAGE_DIR%
echo ------------------------------------------------------------

rem Stage only what the user needs (no obj/CMake files, no runtime Data).
rem STAGE_DIR is a direct child of BUILD_ROOT, derived only from the fixed menu.
if exist "%STAGE_DIR%" rmdir /S /Q "%STAGE_DIR%"
if exist "%STAGE_DIR%" (
    echo [ERROR] Cannot clear stage folder: "%STAGE_DIR%"
    goto :package_fail
)
mkdir "%STAGE_DIR%"
if errorlevel 1 goto :package_fail
copy /Y "%BUILD_DIR%\TestTool.exe" "%STAGE_DIR%\" >nul || goto :package_fail
copy /Y "%FFMPEG_BIN%\*.dll" "%STAGE_DIR%\" >nul || goto :package_fail

if /I "%TOOLCHAIN%"=="msvc" goto :package_msvc

rem MinGW: libstdc++/libgcc DLLs are deployed beside the exe; no VC++ needed.
set "PATH=%QT_ROOT%\Tools\%TOOLCHAIN%\bin;%QT_DIR%\bin;%PATH%"
"%QT_DIR%\bin\windeployqt.exe" --release --compiler-runtime --no-translations "%STAGE_DIR%\TestTool.exe"
if errorlevel 1 goto :package_deploy_fail
goto :package_compile

:package_msvc
call :find_vs
if errorlevel 1 goto :package_fail
set "PATH=%QT_DIR%\bin;%PATH%"
"%QT_DIR%\bin\windeployqt.exe" --release --no-compiler-runtime --no-translations "%STAGE_DIR%\TestTool.exe"
if errorlevel 1 goto :package_deploy_fail
if /I "%PKG_MODE%"=="admin" goto :package_msvc_admin

rem User mode cannot install VC++ (needs admin): ship the CRT DLLs app-local.
set "CRT_DIR="
for /D %%D in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do if exist "%%~fD\vcruntime140.dll" set "CRT_DIR=%%~fD"
if not defined CRT_DIR (
    echo [ERROR] VC++ CRT DLLs not found under "%VCToolsRedistDir%x64"
    goto :package_fail
)
echo   VC++ CRT  : app-local from %CRT_DIR%
copy /Y "%CRT_DIR%\*.dll" "%STAGE_DIR%\" >nul || goto :package_fail
goto :package_compile

:package_msvc_admin
rem Admin mode: bundle vc_redist and install it when missing or too old.
set "VC_REDIST=%VCToolsRedistDir%vc_redist.x64.exe"
if not exist "%VC_REDIST%" (
    echo [ERROR] vc_redist.x64.exe not found: "%VC_REDIST%"
    goto :package_fail
)
rem Compare the complete bundled runtime version, including its build/revision.
set "VC_VERSION="
for /F %%V in ('powershell -NoProfile -Command "$v = (Get-Item -LiteralPath $env:VC_REDIST).VersionInfo; '{0}.{1}.{2}.{3}' -f $v.FileMajorPart,$v.FileMinorPart,$v.FileBuildPart,$v.FilePrivatePart"') do set "VC_VERSION=%%V"
if not defined VC_VERSION (
    echo [ERROR] Cannot read the bundled VC++ Redistributable version.
    goto :package_fail
)
echo   VC++      : %VC_REDIST% (requires %VC_VERSION%+)
set ISCC_DEFS="/DVCRedist=%VC_REDIST%" "/DVCVersion=%VC_VERSION%"

:package_compile
for /F %%V in ('powershell -NoProfile -Command "Get-Date -Format yyyy.MM.dd"') do set "APP_VERSION=%%V"
if not exist "%DIST_DIR%" mkdir "%DIST_DIR%"
echo.
echo [Installer] Compiling with Inno Setup...
"%ISCC%" /Q "/DSourceDir=%STAGE_DIR%" "/DOutputDir=%DIST_DIR%" "/DInstallMode=%PKG_MODE%" "/DAppVersion=%APP_VERSION%" "/DIconFile=%ICON_FILE%" %ISCC_DEFS% "%ISS_FILE%"
if errorlevel 1 (
    echo [ERROR] Inno Setup compile failed.
    goto :package_fail
)
echo.
if /I "%PKG_MODE%"=="admin" (set "MODE_NAME=Admin") else (set "MODE_NAME=User")
echo [OK] %DIST_DIR%\TestTool_Setup_%MODE_NAME%_%APP_VERSION%.exe
endlocal & exit /b 0

:package_deploy_fail
echo [ERROR] windeployqt failed.
:package_fail
endlocal & exit /b 1

rem :build <Qt version> <Qt kit> <toolchain> <config> <clean Y/N>
:build
setlocal
set "QT_VER=%~1"
set "QT_KIT=%~2"
set "TOOLCHAIN=%~3"
set "CONFIG=%~4"
set "DO_CLEAN=%~5"
set "QT_DIR=%QT_ROOT%\%QT_VER%\%QT_KIT%"
set "BUILD_DIR=%BUILD_ROOT%\Batch_Qt%QT_VER%_%QT_KIT%_%CONFIG%"

echo.
echo ------------------------------------------------------------
echo   Qt %QT_VER% / %QT_KIT% / %TOOLCHAIN% / %CONFIG%
echo   Build dir : %BUILD_DIR%
echo ------------------------------------------------------------

if not exist "%QT_DIR%\bin\qmake.exe" (
    echo [ERROR] Qt kit not found: "%QT_DIR%"
    goto :build_fail
)

if /I "%TOOLCHAIN%"=="msvc" goto :setup_msvc
goto :setup_mingw

:setup_msvc
call :find_vs
if errorlevel 1 goto :build_fail
set "CXX_COMPILER=cl"
set "PATH=%QT_DIR%\bin;%NINJA_DIR%;%PATH%"
goto :configure

:setup_mingw
set "MINGW_DIR=%QT_ROOT%\Tools\%TOOLCHAIN%"
if not exist "%MINGW_DIR%\bin\g++.exe" (
    echo [ERROR] MinGW not found: "%MINGW_DIR%"
    goto :build_fail
)
echo   MinGW     : %MINGW_DIR%
set "CXX_COMPILER=%MINGW_DIR%\bin\g++.exe"
set "PATH=%MINGW_DIR%\bin;%QT_DIR%\bin;%NINJA_DIR%;%PATH%"
goto :configure

:configure
if /I "%DO_CLEAN%"=="Y" if exist "%BUILD_DIR%" (
    echo   Cleaning build folder...
    rmdir /S /Q "%BUILD_DIR%"
)

echo.
echo [1/2] Configure
"%CMAKE_EXE%" -S "%PROJECT_DIR%" -B "%BUILD_DIR%" -G Ninja ^
    -DCMAKE_BUILD_TYPE=%CONFIG% ^
    -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
    -DCMAKE_CXX_COMPILER="%CXX_COMPILER%" ^
    -DCMAKE_MAKE_PROGRAM="%NINJA_DIR%\ninja.exe"
if errorlevel 1 (
    echo [ERROR] CMake configure failed.
    goto :build_fail
)

echo.
echo [2/2] Build
"%CMAKE_EXE%" --build "%BUILD_DIR%" --parallel
if errorlevel 1 (
    echo [ERROR] Build failed.
    goto :build_fail
)

echo.
echo [OK] %BUILD_DIR%\TestTool.exe
endlocal & exit /b 0

:build_fail
endlocal & exit /b 1
