#!/usr/bin/env bash

#
# Build OpenCPN for the iOS simulator (Apple silicon), see buildios/README.md.
# The dependencies come from ci/ios-deps.sh in cache/ios; parts that are
# already there (as in the GitHub workflow) are not built again.
#

set -xe

cache_dir=$(pwd)/cache/ios
ci/ios-deps.sh "${cache_dir}"

qt_dir="${cache_dir}/qt"
cmake -S . -B build-ios -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="${qt_dir}/ios_simulator_arm64/lib/cmake/Qt6/qt.toolchain.cmake" \
  -DQT_HOST_PATH="${qt_dir}/macos" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_BUILD_TYPE=Release \
  -DOCPN_IOS_DEPS="${cache_dir}/deps" \
  -DwxWidgets_DIR="${cache_dir}/wx/lib/cmake/wxWidgets-3.3"

cmake --build build-ios --parallel $(sysctl -n hw.ncpu)
