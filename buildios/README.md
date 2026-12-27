# iOS build

OpenCPN on iOS uses wxWidgets with the Qt toolkit (wxQt), linked
statically, and OpenGL ES 2 through Qt. The build is selected in the top
level CMakeLists.txt when `CMAKE_SYSTEM_NAME` is `iOS`; the rest is in
`buildios/ios.cmake`.

The build makes `build-ios/opencpn.app` for the iOS simulator. The code
that only iOS needs is in `ios/`: the functions the core calls through
`model/ios_hooks.h` and `gui/ios_gui_hooks.h`. The build files are in
`buildios/`. This follows the Android port, which has its code in
`android/` and its build in `buildandroid/`.

- `ios.cmake`: the libraries and the app target.
- `ios-bundle.cmake`: the shared data and the translations, in
  `SharedSupport/` in the bundle as on macOS.
- `Info.plist.in`: the app's Info.plist.
- `finish-bundle.sh`: the app icon (made from `buildosx/opencpn.icns`)
  and the compiled launch screen, after the link step.

## Requirements

- macOS on Apple silicon with Xcode, CMake 3.21 or later and Ninja.
- Qt 6.12.0 for macOS and for the iOS simulator (qtbase).
- wxWidgets 3.3.4 built with the Qt toolkit, with
  `buildios/wxWidgets-3.3.4-ios.patch` applied.
- OpenSSL and libcurl built for the iOS simulator.
- `msgfmt` (Homebrew gettext) for the translations.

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

## Running

The GitHub workflow uploads the app as the `opencpn-ios-simulator`
artifact. To run it, or a local build, in a booted simulator:

    xcrun simctl install booted build-ios/opencpn.app
    xcrun simctl launch booted org.opencpn.opencpn
