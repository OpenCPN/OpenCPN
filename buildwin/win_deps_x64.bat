:: Download OpenCPN prebuilt dependencies
::
@echo on
setlocal enabledelayedexpansion

set "CACHE_DIR=%~dp0..\cache"
if not defined OCPN_VCPKG_ROOT set "OCPN_VCPKG_ROOT=%CACHE_DIR%\vcpkg"
if not exist "%CACHE_DIR%" mkdir "%CACHE_DIR%"

:: Install Poedit if required
msgmerge --version >nul 2>&1
if errorlevel 1 (
  choco install poedit -y --no-progress
  if errorlevel 1 exit /b 1
  set "PATH=%PATH%;C:\Program Files (x86)\Poedit\Gettexttools\bin"
)

:: Install git if required.
git --version >nul 2>&1
if errorlevel 1 (
  choco install git -y --no-progress
  if errorlevel 1 exit /b 1
)

makensis /VERSION >nul 2>&1
if errorlevel 1 (
  echo Installing nsis tools using choco
  choco install nsis -y --no-progress
  if errorlevel 1 exit /b 1
  set "PATH=%PATH%;C:\Program Files (x86)\NSIS;C:\Program Files\NSIS"
)
makensis /VERSION >nul 2>&1
if errorlevel 1 exit /b 1

:: install wget as required
wget --version >nul 2>&1 || choco install wget -y --no-progress || exit /b 1

if not exist "%OCPN_VCPKG_ROOT%\bootstrap-vcpkg.bat" (
  git clone https://github.com/microsoft/vcpkg "%OCPN_VCPKG_ROOT%"
  if errorlevel 1 exit /b 1
)
set "VCPKG_DISABLE_METRICS=1"
call "%OCPN_VCPKG_ROOT%\bootstrap-vcpkg.bat" -disableMetrics
if errorlevel 1 exit /b 1
echo After Bootstrap
call "%OCPN_VCPKG_ROOT%\vcpkg.exe" install openssl:x64-windows curl:x64-windows libarchive:x64-windows glew:x64-windows liblzma:x64-windows --debug
if errorlevel 1 exit /b 1
echo After vcpkg intall...

echo The current working directory is: %CD%
echo The batch file is located in: %~dp0

:: If needed, download wxWidgets binary build.

echo The cache directory is: %CACHE_DIR%

set "GITHUB_DL=https://github.com/wxWidgets/wxWidgets/releases/download"
if not exist "%CACHE_DIR%\wxWidgets-3.3.4" (
  pushd "%CACHE_DIR%"
::  wget -nv %GITHUB_DL%/v3.2.1/wxMSW-3.2.1_vc14x_Dev.7z
::  7z x -y -o%CACHE_DIR%\wxWidgets-3.2.1 wxMSW-3.2.1_vc14x_Dev.7z
::  wget -nv %GITHUB_DL%/v3.2.1/wxWidgets-3.2.1-headers.7z
::  7z x -y -o%CACHE_DIR%\wxWidgets-3.2.1 wxWidgets-3.2.1-headers.7z
::  wget -nv %GITHUB_DL%/v3.2.1/wxMSW-3.2.1_vc14x_ReleaseDLL.7z
::  7z x -y -o%CACHE_DIR%\wxWidgets-3.2.1 wxMSW-3.2.1_vc14x_ReleaseDLL.7z
  wget -nv %GITHUB_DL%/v3.3.4/wxMSW-3.3.4_vc14x_x64_Dev.7z
  7z x -y -o%CACHE_DIR%\wxWidgets-3.3.4 wxMSW-3.3.4_vc14x_x64_Dev.7z
  wget -nv %GITHUB_DL%/v3.3.4/wxWidgets-3.3.4-headers.7z
  7z x -y -o%CACHE_DIR%\wxWidgets-3.3.4 wxWidgets-3.3.4-headers.7z
  wget -nv %GITHUB_DL%/v3.3.4/wxMSW-3.3.4_vc14x_x64_ReleaseDLL.7z
  7z x -y -o%CACHE_DIR%\wxWidgets-3.3.4 wxMSW-3.3.4_vc14x_x64_ReleaseDLL.7z
  popd
)


:: Create cache\wx-config.bat, paths to downloaded wxWidgets.
set "WXWIN=!CACHE_DIR!\wxWidgets-3.3.4"
echo set "wxWidgets_ROOT_DIR=%WXWIN%" > %CACHE_DIR%\wx-config.bat
echo set "wxWidgets_LIB_DIR=%WXWIN%\lib\vc14x_x64_dll" >> %CACHE_DIR%\wx-config.bat

:: Verify
@echo on
type %CACHE_DIR%\wx-config.bat

:: Make sure the pre-compiled vcpkg libraries are in place
:: Every copy below is required: stop on a missing file instead of letting a
:: renamed library silently drop out of the build or the installer.

set "vcpkg=%OCPN_VCPKG_ROOT%\installed\x64-windows"
set "dest=%CACHE_DIR%\buildwin"
if not exist "%dest%" mkdir "%dest%"
if not exist "%dest%\include" mkdir "%dest%\include"

echo vcpkg=[%vcpkg%]
echo dest=[%dest%]
dir "%vcpkg%\lib\archive.lib"
dir "%dest%"

:: libarchive
copy "%vcpkg%\lib\archive.lib" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\archive.dll" "%dest%\" || exit /b 1
copy "%vcpkg%\include\archive.h" "%dest%\include\" || exit /b 1
copy "%vcpkg%\include\archive_entry.h" "%dest%\include\" || exit /b 1
copy "%vcpkg%\include\lzma.h" "%dest%\include\" || exit /b 1

:: libarchive's own runtime dependencies (lzma, bz2, zlib, lz4, zstd)

copy "%vcpkg%\bin\bz2.dll" "%dest%\" || exit /b 1
:: Older vcpkg builds of libarchive also used libxml2; current ones do not
:: install it, so copy it only if present.
if exist "%vcpkg%\bin\libxml2.dll" (
  copy "%vcpkg%\bin\libxml2.dll" "%dest%\" || exit /b 1
)
copy "%vcpkg%\bin\lz4.dll" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\zstd.dll" "%dest%\" || exit /b 1

::LZMA
copy "%vcpkg%\lib\lzma.lib" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\liblzma.dll" "%dest%\" || exit /b 1
copy "%vcpkg%\include\lzma.h" "%dest%\include\" || exit /b 1
if not exist "%dest%\include\lzma" mkdir "%dest%\include\lzma"
xcopy "%vcpkg%\include\lzma" "%dest%\include\lzma"  /I /s /y /q || exit /b 1

:: zlib. vcpkg's zlib up to 1.3.x installs z.lib/z.dll; zlib 1.4 (in vcpkg
:: since 2026-11-13) names them libz.lib/libz.dll when built with MSVC. Use
:: the old names if present, else the new ones. The import library is always
:: copied as z.lib, the name CMake's FindZLIB looks for here; the DLL keeps
:: its own name, which the import library refers to (see CMakeLists.txt).
set "zlib_name=z"
if not exist "%vcpkg%\lib\z.lib" set "zlib_name=libz"
copy "%vcpkg%\lib\%zlib_name%.lib" "%dest%\z.lib" || exit /b 1
copy "%vcpkg%\bin\%zlib_name%.dll" "%dest%\" || exit /b 1
copy "%vcpkg%\include\zlib.h" "%dest%\include" || exit /b 1
copy "%vcpkg%\include\zconf.h" "%dest%\include" || exit /b 1

:: curl
copy "%vcpkg%\lib\libcurl.lib" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\libcurl.dll" "%dest%\" || exit /b 1

:: curl headers (model/CMakeLists.txt sets CURL_INCLUDE_DIRS to cache/buildwin/include)
mkdir "%dest%\include\curl"
xcopy "%vcpkg%\include\curl" "%dest%\include\curl"  /I /s /y /q || exit /b 1

: openssl
copy "%vcpkg%\lib\libssl.lib" "%dest%\" || exit /b 1
copy "%vcpkg%\lib\libcrypto.lib" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\libssl-3-x64.dll" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\libcrypto-3-x64.dll" "%dest%\" || exit /b 1
mkdir "%dest%\include\openssl"
xcopy "%vcpkg%\include\openssl" "%dest%\include\openssl"  /I /s /y /q || exit /b 1

:: GLEW
mkdir "%dest%\include\glew"
copy "%vcpkg%\include\GL\glew.h" "%dest%\include\glew\" || exit /b 1
copy "%vcpkg%\include\GL\wglew.h" "%dest%\include\glew\" || exit /b 1
copy "%vcpkg%\include\GL\eglew.h" "%dest%\include\glew\" || exit /b 1
copy "%vcpkg%\lib\glew32.lib" "%dest%\" || exit /b 1
copy "%vcpkg%\bin\glew32.dll" "%dest%\" || exit /b 1


:: Current Mozilla CA bundle for curl
curl.exe -fL https://curl.se/ca/cacert.pem -o "%dest%\curl-ca-bundle.crt"
if errorlevel 1 exit /b 1

echo Leaving win_deps_x64.bat
