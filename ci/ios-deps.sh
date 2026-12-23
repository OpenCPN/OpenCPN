#!/usr/bin/env bash

#
# Download Qt for iOS and build wxWidgets (Qt toolkit), OpenSSL and libcurl
# as static libraries for the iOS simulator on Apple silicon.
#
# Usage: ci/ios-deps.sh [cache_dir]   (default: cache/ios)
#
# Everything ends up in cache_dir:
#   qt/macos                 Qt for the build host
#   qt/ios_simulator_arm64   Qt for the iOS simulator
#   wx                       wxWidgets install prefix
#   deps                     OpenSSL and libcurl install prefix
# Parts that are already there are not built again. The Qt, wxWidgets,
# OpenSSL and curl downloads are checked against the SHA-256 below before
# they are used; tools installed with brew are not checked.
#

set -xe

cache_dir=$(mkdir -p "${1:-cache/ios}" && cd "${1:-cache/ios}" && pwd)
scriptdir=$(cd "$(dirname "$0")" && pwd)
ncpu=$(sysctl -n hw.ncpu)

qt_version="6.12.0"
qt_build="6.12.0-0-202609280346"
qt_host_sha256="1e0df66ed17ae97997971ff481983c5c0b7497a52ef52f699725701401fd80ee"
qt_ios_sha256="851f22c46b128bc84121195c86ff4bd0c8e1564d9cffb466632f3eb07e0907d4"
wx_version="3.3.4"
wx_sha256="815c16cafa4fcbfcf25c5c0a3418309c62257b8a3b6f91d85a1367a134f98c98"
openssl_version="3.5.9"
openssl_sha256="603f5602e2eef00d77fbd429d34dcd5822bb301757a1bc9cdb24c670f1eb859a"
curl_version="8.23.0"
curl_sha256="8dadd7d2536a314f982ad05a651b713f426bf7d02cc2c76cffb9796f2218e6c5"
ios_target="18.0"

qt_dir="${cache_dir}/qt"
qt_repo="https://download.qt.io/online/qtsdkrepository/mac_x64"
qt_v=${qt_version//./}

command -v ninja > /dev/null || brew install ninja

mkdir -p "${cache_dir}/src"
cd "${cache_dir}/src"

# Download $1 to $2 unless it is there, and check its SHA-256 against $3.
# A new download only gets its final name after the check. A file that
# fails the check is deleted.
download() {
  if [ -f "$2" ]; then
    echo "$3  $2" | shasum -a 256 -c - || { rm -f "$2"; exit 1; }
  else
    curl -fsSL -o "$2.part" "$1"
    echo "$3  $2.part" | shasum -a 256 -c - || { rm -f "$2.part"; exit 1; }
    mv "$2.part" "$2"
  fi
}

#
# Qt for iOS and for the macOS host (qtbase only)
#
if [ "$(cat "${qt_dir}/build" 2> /dev/null)" != "${qt_build}" ]; then
  if command -v 7z > /dev/null; then
    sevenzip=7z
  else
    brew install sevenzip
    sevenzip=7zz
  fi
  download \
    "${qt_repo}/desktop/qt6_${qt_v}/qt6_${qt_v}/qt.qt6.${qt_v}.clang_64/${qt_build}qtbase-MacOS-MacOS_26-Clang-MacOS-MacOS_26-X86_64-ARM64.7z" \
    qtbase-macos.7z ${qt_host_sha256}
  download \
    "${qt_repo}/ios/qt6_${qt_v}/qt6_${qt_v}_simulator_arm64/qt.qt6.${qt_v}.qtforios.simulator_arm64/${qt_build}qtbase-MacOS-MacOS_26-Clang-IOS-IOS_ANY-ARM64-Simulator.7z" \
    qtbase-ios-simulator.7z ${qt_ios_sha256}
  rm -rf "${qt_dir}"
  mkdir -p "${qt_dir}/macos" "${qt_dir}/ios_simulator_arm64"
  ${sevenzip} x -y -bd -o"${qt_dir}/macos" qtbase-macos.7z > /dev/null
  ${sevenzip} x -y -bd -o"${qt_dir}/ios_simulator_arm64" \
    qtbase-ios-simulator.7z > /dev/null
  echo "${qt_build}" > "${qt_dir}/build"
  rm -f qtbase-macos.7z qtbase-ios-simulator.7z
fi

qt_cmake_args=(
  -DCMAKE_TOOLCHAIN_FILE="${qt_dir}/ios_simulator_arm64/lib/cmake/Qt6/qt.toolchain.cmake"
  -DQT_HOST_PATH="${qt_dir}/macos"
  -DCMAKE_OSX_DEPLOYMENT_TARGET=${ios_target}
)

#
# wxWidgets with the Qt toolkit
#
if [ ! -f "${cache_dir}/wx/lib/cmake/wxWidgets-3.3/wxWidgetsConfig.cmake" ]
then
  download \
    https://github.com/wxWidgets/wxWidgets/releases/download/v${wx_version}/wxWidgets-${wx_version}.tar.bz2 \
    wxWidgets-${wx_version}.tar.bz2 ${wx_sha256}
  rm -rf wxWidgets-${wx_version}
  tar xjf wxWidgets-${wx_version}.tar.bz2
  cd wxWidgets-${wx_version}
  patch -p1 < "${scriptdir}/../buildios/wxWidgets-${wx_version}-ios.patch"
  cmake -S . -B build -G Ninja "${qt_cmake_args[@]}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${cache_dir}/wx" \
    -DwxBUILD_TOOLKIT=qt \
    -DwxBUILD_SHARED=OFF \
    -DwxBUILD_SAMPLES=OFF \
    -DwxBUILD_TESTS=OFF \
    -DwxBUILD_DEMOS=OFF \
    -DwxBUILD_BENCHMARKS=OFF \
    -DwxUSE_STD_CONTAINERS=OFF \
    -DwxUSE_WEBVIEW=OFF \
    -DwxUSE_MEDIACTRL=OFF \
    -DwxUSE_STC=OFF \
    -DwxUSE_RIBBON=OFF \
    -DwxUSE_PROPGRID=OFF \
    -DwxUSE_FSWATCHER=OFF \
    -DwxUSE_JOYSTICK=OFF \
    -DwxUSE_DIALUP_MANAGER=OFF \
    -DwxUSE_SECRETSTORE=OFF \
    -DwxUSE_LIBSDL=OFF \
    -DwxUSE_LIBNOTIFY=OFF \
    -DwxUSE_LIBMSPACK=OFF \
    -DwxUSE_LIBLZMA=OFF \
    -DwxUSE_ZLIB=builtin \
    -DwxUSE_LIBPNG=builtin \
    -DwxUSE_LIBJPEG=sys \
    -DJPEG_INCLUDE_DIR="${qt_dir}/ios_simulator_arm64/include/QtJpeg" \
    -DJPEG_LIBRARY="${qt_dir}/ios_simulator_arm64/lib/libQt6BundledLibjpeg.a" \
    -DwxUSE_LIBTIFF=builtin \
    -DwxUSE_LIBWEBP=builtin \
    -DwxUSE_EXPAT=builtin \
    -DwxUSE_REGEX=builtin \
    -DwxUSE_NANOSVG=builtin \
    -DwxUSE_OPENGL=ON
  cmake --build build --parallel ${ncpu}
  cmake --install build
  cd ..
  rm -rf wxWidgets-${wx_version} wxWidgets-${wx_version}.tar.bz2
fi

#
# OpenSSL
#
if [ ! -f "${cache_dir}/deps/lib/libssl.a" ]; then
  download \
    https://github.com/openssl/openssl/releases/download/openssl-${openssl_version}/openssl-${openssl_version}.tar.gz \
    openssl-${openssl_version}.tar.gz ${openssl_sha256}
  rm -rf openssl-${openssl_version}
  tar xzf openssl-${openssl_version}.tar.gz
  cd openssl-${openssl_version}
  ./Configure iossimulator-arm64-xcrun no-shared no-tests no-apps no-docs \
    no-module no-engine -mios-simulator-version-min=${ios_target} \
    --prefix="${cache_dir}/deps" --libdir=lib
  make -j ${ncpu} build_libs
  make install_dev
  cd ..
  rm -rf openssl-${openssl_version} openssl-${openssl_version}.tar.gz
fi

#
# libcurl, with OpenSSL and the iOS trust store
#
if [ ! -f "${cache_dir}/deps/lib/libcurl.a" ]; then
  download \
    https://github.com/curl/curl/releases/download/curl-${curl_version//./_}/curl-${curl_version}.tar.xz \
    curl-${curl_version}.tar.xz ${curl_sha256}
  rm -rf curl-${curl_version}
  tar xJf curl-${curl_version}.tar.xz
  cmake -S curl-${curl_version} -B curl-${curl_version}/build -G Ninja \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphonesimulator \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=${ios_target} \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${cache_dir}/deps" \
    -DBUILD_SHARED_LIBS=OFF \
    -DBUILD_STATIC_LIBS=ON \
    -DBUILD_CURL_EXE=OFF \
    -DBUILD_TESTING=OFF \
    -DBUILD_LIBCURL_DOCS=OFF \
    -DBUILD_MISC_DOCS=OFF \
    -DENABLE_CURL_MANUAL=OFF \
    -DCURL_USE_OPENSSL=ON \
    -DOPENSSL_ROOT_DIR="${cache_dir}/deps" \
    -DOPENSSL_INCLUDE_DIR="${cache_dir}/deps/include" \
    -DOPENSSL_SSL_LIBRARY="${cache_dir}/deps/lib/libssl.a" \
    -DOPENSSL_CRYPTO_LIBRARY="${cache_dir}/deps/lib/libcrypto.a" \
    -DOPENSSL_USE_STATIC_LIBS=ON \
    -DUSE_APPLE_SECTRUST=ON \
    -DCURL_CA_BUNDLE=none \
    -DCURL_CA_PATH=none \
    -DCURL_USE_LIBPSL=OFF \
    -DCURL_USE_LIBSSH2=OFF \
    -DUSE_LIBIDN2=OFF \
    -DUSE_NGHTTP2=OFF \
    -DCURL_BROTLI=OFF \
    -DCURL_ZSTD=OFF \
    -DCURL_ZLIB=ON
  cmake --build curl-${curl_version}/build --parallel ${ncpu}
  cmake --install curl-${curl_version}/build
  rm -rf curl-${curl_version} curl-${curl_version}.tar.xz
fi
