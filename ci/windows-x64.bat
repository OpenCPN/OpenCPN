:: Build script for appveyor, https://www.appveyor.com
:: Builds one version linked against wxWidgets 3.4

@echo off
setlocal enabledelayedexpansion

set "SCRIPTDIR=%~dp0"

:: %CONFIGURATION% comes from environment, set a default if invoked elsewise.
if "%CONFIGURATION%" == "" set "CONFIGURATION=Release"

:: On GA, set up N:, see below
::if exist D:\a\OpenCPN\OpenCPN (subst N: D:\a\OpenCPN\OpenCPN)

:: If N: exists it is used as base dir to sanitize source file paths
:: in pdb.
::if exist N:\ (
::  n:
::  cd \
::  echo "Using virtual drive N: as base path"
::)

if not defined VCINSTALLDIR (
  for /f "tokens=* USEBACKQ" %%p in (
    `"%programfiles(x86)%\Microsoft Visual Studio\Installer\vswhere" ^
    -latest -property installationPath`
  ) do call "%%p\Common7\Tools\vsDevCmd.bat"
)

set "PATH=%PATH%;C:\Program Files (x86)\NSIS;C:\Program Files (x86)\NSIS\Bin;C:\Program Files\NSIS;C:\Program Files\NSIS\Bin"
call %SCRIPTDIR%..\buildwin\win_deps_x64.bat wx34
if errorlevel 1 exit /b 1
set "GIT_EXE="
for /f "delims=" %%G in ('where git.exe') do if not defined GIT_EXE set "GIT_EXE=%%G"
if not defined GIT_EXE exit /b 1
for %%G in ("!GIT_EXE!") do set "GIT_ROOT=%%~dpG.."
if not exist "!GIT_ROOT!\bin\bash.exe" exit /b 1
if not exist "!GIT_ROOT!\usr\bin\patch.exe" exit /b 1
set "GIT_BASH=!GIT_ROOT!\bin\bash.exe"
set "PATH=!PATH!;!GIT_ROOT!\bin;!GIT_ROOT!\usr\bin"
call %SCRIPTDIR%..\cache\wx-config.bat
set "PATH=%PATH%;%SCRIPTDIR%..\cache\buildwin"
echo USING wxWidgets_LIB_DIR: !wxWidgets_LIB_DIR!
echo USING wxWidgets_ROOT_DIR: !wxWidgets_ROOT_DIR!

echo === wxWidgets tree ===
dir "%wxWidgets_ROOT_DIR%"
echo === include ===
dir "%wxWidgets_ROOT_DIR%\include"
echo === lib ===
dir "%wxWidgets_LIB_DIR%"
echo === setup.h ===
dir "%wxWidgets_LIB_DIR%\wx"
echo === wx libs ===
dir "%wxWidgets_LIB_DIR%\*.lib"

where wxmsw34u_qa_vc14x_x64.dll >nul 2>&1
if errorlevel 1 (
  set "PATH=%PATH%;%wxWidgets_LIB_DIR%"
  echo Appending %wxWidgets_LIB_DIR% to PATH
)


if exist build (rmdir /s /q build)
mkdir build && cd build

echo The build directory is: %CD%


:: This id done in win_deps.bat, but for some reason stopped
:: working since 2024-02-28, so work it around here
set "PATH=!PATH!;%PROGRAMFILES%\Poedit\Gettexttools\bin;%PROGRAMFILES(x86)%\Poedit\Gettexttools\bin;!wxWidgets_LIB_DIR!;%SCRIPTDIR%..\cache\buildwin"
msgmerge --version >nul 2>&1
if errorlevel 1 exit /b 1
msgfmt --version >nul 2>&1
if errorlevel 1 exit /b 1

@echo on

echo wxWidgets_LIB_DIR=[!wxWidgets_LIB_DIR!]
echo wxWidgets_ROOT_DIR=[!wxWidgets_ROOT_DIR!]

cmake -A x64 -G "Visual Studio 17 2022" ^
    -DCMAKE_BUILD_TYPE=%CONFIGURATION% ^
    -DwxWidgets_LIB_DIR="!wxWidgets_LIB_DIR!" ^
    -DwxWidgets_ROOT_DIR="!wxWidgets_ROOT_DIR!" ^
    -DwxWidgets_CONFIGURATION=mswu ^
    -DOCPN_TARGET_TUPLE=msvc-64;10;x86_64 ^
    -DOCPN_CI_BUILD=ON ^
    -DOCPN_BUNDLE_WXDLLS=ON ^
    -DOCPN_RELEASE=0 ^
    -DCMAKE_INSTALL_PREFIX="%cd%/test/%CONFIGURATION%" ^
    -DOCPN_BUILD_TEST=ON ^
    ..
if errorlevel 1 exit /b 1

makensis /VERSION
if errorlevel 1 exit /b 1

cmake --build . --target package --config %CONFIGURATION%
if errorlevel 1 exit /b 1

dir *.exe

:: Rename setup.exe artifact before upload
for %%F in ("opencpn_*_setup.exe") do ren "%%F" "%%~nF_x64.exe"
if errorlevel 1 exit /b 1

:: Verify
dir "opencpn_*_setup_x64.exe"

::type D:\a\OpenCPN\OpenCPN\build\NSIS.template.in

echo ===== NSIS template =====
findstr /n /i "InstallDir" NSIS.template.in

echo ===== CPack NSIS script =====
findstr /n /i "InstallDirRegKey InstallDir InstallLocation ReadRegStr INSTDIR" _CPack_Packages\win64\NSIS\project.nsi

::type D:\a\OpenCPN\OpenCPN\build\_CPack_Packages\win64\NSIS\project.nsi
::type D:\a\OpenCPN\OpenCPN\build\_CPack_Packages\win64\NSIS\NSISOutput.log

echo Build complete.

:: Compress pdb and mark with git hash
if "%GITHUB_SHA%" == "" for /f %%H in ('git rev-parse --short=8 HEAD') do set "GITHUB_SHA=%%H"
"!GIT_BASH!" -c ^
  "tar czf opencpn+%GITHUB_SHA:~0,8%.pdb.tar.gz %CONFIGURATION%/opencpn.pdb"
@echo off

:: Display dependencies debug info
echo import glob; import subprocess > ldd.py
echo lib = glob.glob("%CONFIGURATION%/opencpn.exe")[0] >> ldd.py
echo subprocess.call(['dumpbin', '/dependents', lib], shell=True) >> ldd.py
python ldd.py
