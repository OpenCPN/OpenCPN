#[[
iOS build, included from the top level CMakeLists.txt when CMAKE_SYSTEM_NAME
is iOS.

OpenCPN on iOS uses wxWidgets on Qt (wxQt) as static libraries and renders
with OpenGL ES 2 through Qt, like the Android build. See buildios/README.md
for the prerequisites and ci/github-build-ios.sh for a complete build.

For now this compiles the OpenCPN libraries, the model and the GUI sources
as static libraries. The application is added here as the iOS changes come
in on the feature-ios-port branch.

Variables:
  OCPN_IOS_DEPS  Install prefix of libcurl and OpenSSL built for iOS
                 (include/, lib/).
  wxWidgets_DIR  lib/cmake/wxWidgets-3.3 of a wxQt build for iOS.
#]]

cmake_minimum_required(VERSION 3.21)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(OCPN_IOS_DEPS "" CACHE PATH "Prefix of libcurl and OpenSSL for iOS")
if (NOT OCPN_IOS_DEPS)
  message(FATAL_ERROR "OCPN_IOS_DEPS is not set, see buildios/README.md")
endif ()

include(${CMAKE_SOURCE_DIR}/VERSION.cmake)
set(PACKAGE_NAME opencpn)
set(PACKAGE_VERSION "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH}")

#
# Qt and wxWidgets
#
find_package(
  Qt6 REQUIRED
  COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets PrintSupport Test
)
# OpenCPN does not use moc, uic or rcc.
set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)

find_package(wxWidgets 3.3 REQUIRED CONFIG)
get_target_property(wxWidgets_INCLUDE_DIRS wx::wxbase
                    INTERFACE_INCLUDE_DIRECTORIES)
set(wxWidgets_LIBRARIES
    wx::wxcore wx::wxadv wx::wxaui wx::wxgl wx::wxhtml wx::wxxml
    wx::wxnet wx::wxqa wx::wxbase
)
# libs/texcmp includes wxWidgets_USE_FILE; the wx targets already carry
# everything it would set.
set(wxWidgets_USE_FILE ${CMAKE_CURRENT_LIST_DIR}/empty.cmake)
# All targets get the wx (and through it the Qt) usage requirements, as the
# global wx settings do in the desktop build.
link_libraries(${wxWidgets_LIBRARIES})

#
# Build options
#
set(OCPN_USE_CURL ON)
set(OCPN_USE_EXTERN_CURL ON)
set(OCPN_USE_GARMINHOST ON)
set(USE_GARMINHOST 1)
set(OCPN_USE_NEWSERIAL OFF)
set(OCPN_USE_LZMA OFF)
set(OCPN_USE_GL ON)
set(ocpnUSE_GLES ON)
set(OPENGL_FOUND ON)
set(OPENGLES_FOUND ON)
set(USE_GLES2 ON)
set(OCPN_ENABLE_PORTAUDIO OFF)
set(OCPN_ENABLE_SYSTEM_CMD_SOUND OFF)
set(HAVE_UNISTD_H ON)
set(HAVE_SYS_STAT_H ON)
set(HAVE_SYS_TYPES_H ON)
set(HAVE_DIRENT_H ON)
set(HAVE_LIBGEN_H ON)
set(HAVE_READLINK ON)
set(PKG_TARGET "ios")
# The app's Info.plist and the asset and storyboard compilers need it.
if (NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  message(FATAL_ERROR "Set CMAKE_OSX_DEPLOYMENT_TARGET, for example 18.0")
endif ()
set(PKG_TARGET_VERSION "${CMAKE_OSX_DEPLOYMENT_TARGET}")

# The top level CMakeLists.txt adds this before it includes this file; there
# is no GLEW on iOS, and with it the s52plib GL headers look for GL/glew.h.
remove_definitions(-D__OCPN_USE_GLEW__)
add_compile_definitions(
  __OCPN__IOS__
  ocpnUSE_GL
  ocpnUSE_GLES
  USE_ANDROID_GLES2 # The GLES2 shader path, not Android specific
  USE_GLSL
  USE_GLU_TESS
  HAVE_WX_GESTURE_EVENTS
  ocpnUSE_SVG
  ocpnUSE_wxBitmapBundle
  wxUSE_WEBVIEW=0
  GLES_SILENCE_DEPRECATION
  PREFIX=\"\"
)
add_compile_options(-Wno-deprecated-declarations)

configure_file(${CMAKE_SOURCE_DIR}/cmake/in-files/config.h.in
               ${CMAKE_BINARY_DIR}/include/config.h
)
include_directories(BEFORE ${CMAKE_BINARY_DIR}/include)

#
# libcurl and OpenSSL, built for iOS (see ci/ios-deps.sh)
#
set(CURL_INCLUDE_DIR ${OCPN_IOS_DEPS}/include)
set(CURL_LIBRARY ${OCPN_IOS_DEPS}/lib/libcurl.a)
# CMake's own find module, so that the two variables above decide.
set(CURL_NO_CURL_CMAKE ON)
find_package(CURL REQUIRED)
# Empty the link interface of CURL::libcurl. On a GitHub macOS runner the
# link line also got a plain "curl", a library that does not exist for iOS.
# The libraries that libcurl.a needs are linked below.
set_target_properties(
  CURL::libcurl
  PROPERTIES INTERFACE_LINK_LIBRARIES ""
             INTERFACE_LINK_OPTIONS ""
             INTERFACE_COMPILE_OPTIONS ""
)
set(OPENSSL_INCLUDE_DIR ${OCPN_IOS_DEPS}/include)
set(OPENSSL_SSL_LIBRARY ${OCPN_IOS_DEPS}/lib/libssl.a)
set(OPENSSL_CRYPTO_LIBRARY ${OCPN_IOS_DEPS}/lib/libcrypto.a)
find_package(OpenSSL REQUIRED)

# The SDK has libarchive but no headers; use the headers bundled for Android.
add_library(_ios_libarchive INTERFACE)
target_include_directories(
  _ios_libarchive INTERFACE ${CMAKE_SOURCE_DIR}/buildandroid/libarchive/include
)
target_link_libraries(_ios_libarchive INTERFACE archive)
add_library(ocpn::libarchive ALIAS _ios_libarchive)

#
# Libraries
#
add_subdirectory(libs/nlohmann-json)
foreach (
  _lib
  gl_headers
  glu
  ssl_sha1
  SQLiteCpp
  shapelib
  ShapefileCpp
  std_filesystem
  libtess2
  tinyxml
  wxservdisc
  manual
  s57-charts
  gui
  garmin
  texcmp
  mipmap
  lz4
  IXWebSocket
  gdal
  geoprim
  iso8211
  mdns
  mongoose
  N2KParser
  nmea0183
  observable
  picosha2
  pugixml
  rapidjson
  s52plib
  sqlite
  wxJSON
)
  add_subdirectory(libs/${_lib})
endforeach ()
target_include_directories(
  _GL_HEADERS INTERFACE ${CMAKE_SOURCE_DIR}/libs/gl_headers/android
)

set(SOUND_WX_INCLUDE_DIR "${wxWidgets_INCLUDE_DIRS}" CACHE STRING "" FORCE)
set(SOUND_WX_LIBS "${wxWidgets_LIBRARIES}" CACHE STRING "" FORCE)
add_subdirectory(libs/o_sound)

# libs/serial without the port enumeration, which needs IOKit.
add_library(
  _ios_serial STATIC ${CMAKE_SOURCE_DIR}/libs/serial/src/serial.cc
                     ${CMAKE_SOURCE_DIR}/libs/serial/src/impl/unix.cc
)
target_include_directories(
  _ios_serial PUBLIC ${CMAKE_SOURCE_DIR}/libs/serial/include
)

#
# Model
#
add_subdirectory(model)
target_link_libraries(_OCPN_MODEL INTERFACE _ios_serial)
# The device GPS, compass and barometer use the Android internal GPS driver.
target_sources(
  _model_src
  PRIVATE ${CMAKE_SOURCE_DIR}/model/src/comm_drv_n0183_android_int.cpp
)

#
# The application
#
file(GLOB GUI_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/gui/src/*.cpp)
list(
  APPEND
  GUI_SRC
  ${CMAKE_SOURCE_DIR}/gui/src/mbtiles/mbtiles.cpp
  ${CMAKE_SOURCE_DIR}/gui/src/mbtiles/tile_thread.cpp
  ${CMAKE_SOURCE_DIR}/gui/src/mbtiles/tile_cache.cpp
)
# Windows and Linux only, not on Apple, or not built at all
list(FILTER GUI_SRC EXCLUDE REGEX
     "/(adapter_info|crashprint|ocpn_fontdlg|s57_ocpn_utils)\\.cpp$"
)

# The iOS platform code: the functions declared in model/ios_hooks.h and
# gui/ios_gui_hooks.h.
set(IOS_SRC
    ${CMAKE_SOURCE_DIR}/ios/a11y_workaround.cpp
    ${CMAKE_SOURCE_DIR}/ios/about_dialog.cpp
    ${CMAKE_SOURCE_DIR}/ios/app_active.cpp
    ${CMAKE_SOURCE_DIR}/ios/aui_panes.cpp
    ${CMAKE_SOURCE_DIR}/ios/builtin_plugins.cpp
    ${CMAKE_SOURCE_DIR}/ios/card_corners.cpp
    ${CMAKE_SOURCE_DIR}/ios/connection_row.cpp
    ${CMAKE_SOURCE_DIR}/ios/connection_switch.cpp
    ${CMAKE_SOURCE_DIR}/ios/data_monitor.cpp
    ${CMAKE_SOURCE_DIR}/ios/file_picker.mm
    ${CMAKE_SOURCE_DIR}/ios/frame.cpp
    ${CMAKE_SOURCE_DIR}/ios/grid_tap.cpp
    ${CMAKE_SOURCE_DIR}/ios/icon_combo.cpp
    ${CMAKE_SOURCE_DIR}/ios/internal_gps.mm
    ${CMAKE_SOURCE_DIR}/ios/ios_sound.mm
    ${CMAKE_SOURCE_DIR}/ios/modal_guard.cpp
    ${CMAKE_SOURCE_DIR}/ios/open_in.cpp
    ${CMAKE_SOURCE_DIR}/ios/open_in.mm
    ${CMAKE_SOURCE_DIR}/ios/row_button.cpp
    ${CMAKE_SOURCE_DIR}/ios/options_nav.cpp
    ${CMAKE_SOURCE_DIR}/ios/saved_paths.cpp
    ${CMAKE_SOURCE_DIR}/ios/share_sheet.mm
    ${CMAKE_SOURCE_DIR}/ios/sheet_header.cpp
    ${CMAKE_SOURCE_DIR}/ios/sheet_window.cpp
    ${CMAKE_SOURCE_DIR}/ios/startup_busy.mm
    ${CMAKE_SOURCE_DIR}/ios/touch_gestures.cpp
    ${CMAKE_SOURCE_DIR}/ios/ui_look.mm
    ${CMAKE_SOURCE_DIR}/ios/welcome.mm
)

include(${CMAKE_CURRENT_LIST_DIR}/ios-plugins.cmake)

qt_add_executable(
  opencpn MACOSX_BUNDLE ${GUI_SRC} ${IOS_SRC} ${IOS_PLUGIN_OBJECTS}
)
target_include_directories(
  opencpn
  PRIVATE ${CMAKE_SOURCE_DIR}/gui/include/gui
          ${CMAKE_SOURCE_DIR}/gui/include
          ${CMAKE_SOURCE_DIR}/include
          ${CMAKE_SOURCE_DIR}/resources
          ${CMAKE_SOURCE_DIR}/gui/src/mbtiles
          ${CMAKE_SOURCE_DIR}/ios
)
target_link_libraries(
  opencpn
  PRIVATE ${IOS_PLUGIN_LIBS}
          ocpn::model-src
          ocpn::model
          ocpn::s57-charts
          ocpn::guilib
          ocpn::texcmp
          ocpn::mipmap
          ocpn::lz4
          ocpn::tess2
          ocpn::tinyxml
          ocpn::sqlite_cpp
          ocpn::shapefile_cpp
          ocpn::manual
          ocpn::gl-headers
          ssl::sha1
          GLU_static
          CURL::libcurl
          OpenSSL::SSL
          OpenSSL::Crypto
          Qt6::Widgets
          Qt6::OpenGLWidgets
          Qt6::PrintSupport
          "-framework AVFoundation"
          "-framework CoreFoundation"
          "-framework CoreLocation"
          "-framework OpenGLES"
          "-framework QuartzCore"
          "-framework Security"
          "-framework UIKit"
          z
          bz2
          iconv
)
set(OCPN_IOS_BUNDLE_ID
    "org.opencpn.opencpn"
    CACHE STRING "iOS bundle identifier"
)
set_target_properties(
  opencpn
  PROPERTIES MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_LIST_DIR}/Info.plist.in
             MACOSX_BUNDLE_GUI_IDENTIFIER "${OCPN_IOS_BUNDLE_ID}"
             MACOSX_BUNDLE_BUNDLE_VERSION "${PACKAGE_VERSION}"
             MACOSX_BUNDLE_SHORT_VERSION_STRING "${PACKAGE_VERSION}"
)

include(${CMAKE_CURRENT_LIST_DIR}/ios-bundle.cmake)
ios_bundle_data(opencpn)
ios_bundle_plugin_data(opencpn)
ios_bundle_translations(opencpn)

if (CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
  set(_ios_platform iphonesimulator)
else ()
  set(_ios_platform iphoneos)
endif ()
add_custom_command(
  TARGET opencpn
  POST_BUILD
  COMMAND
    ${CMAKE_CURRENT_LIST_DIR}/finish-bundle.sh
    ${CMAKE_SOURCE_DIR}/buildosx/opencpn.icns
    ${Qt6_DIR}/ios/LaunchScreen.storyboard ${CMAKE_BINARY_DIR}/ios-icon
    $<TARGET_BUNDLE_DIR:opencpn> ${_ios_platform} ${CMAKE_OSX_DEPLOYMENT_TARGET}
  VERBATIM
)
