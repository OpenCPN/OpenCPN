# iOS build

OpenCPN on iOS uses wxWidgets with the Qt toolkit (wxQt), linked
statically, and OpenGL ES 2 through Qt. The build is selected in the top
level CMakeLists.txt when `CMAKE_SYSTEM_NAME` is `iOS`; the rest is in
`buildios/ios.cmake`.

So far it compiles the OpenCPN libraries, the model and the GUI sources.
The application is added as the iOS commits come in on the
`feature-ios-port` branch.

## Requirements

- macOS on Apple silicon with Xcode, CMake 3.21 or later and Ninja.
- Qt 6.12.0 for macOS and for the iOS simulator (qtbase).
- wxWidgets 3.3.4 built with the Qt toolkit, with
  `buildios/wxWidgets-3.3.4-ios.patch` applied.
- OpenSSL and libcurl built for the iOS simulator.

`ci/ios-deps.sh` downloads Qt and builds the other three into
`cache/ios`.

## Building

    ci/github-build-ios.sh

does the same as the GitHub workflow: dependencies, configure and build in
`build-ios`. To configure by hand:

    cmake -S . -B build-ios -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=<qt>/ios_simulator_arm64/lib/cmake/Qt6/qt.toolchain.cmake \
      -DQT_HOST_PATH=<qt>/macos \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
      -DOCPN_IOS_DEPS=<prefix with OpenSSL and libcurl> \
      -DwxWidgets_DIR=<wx prefix>/lib/cmake/wxWidgets-3.3
