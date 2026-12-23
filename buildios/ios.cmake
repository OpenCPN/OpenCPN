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
find_package(CURL REQUIRED)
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
# GUI, as a static library until the application is added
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
# Writes std::string to std::wostringstream, which does not compile with
# wxWidgets 3.3.
list(REMOVE_ITEM GUI_SRC ${CMAKE_SOURCE_DIR}/gui/src/route_printout.cpp)
add_library(_ios_gui STATIC ${GUI_SRC})
target_include_directories(
  _ios_gui
  PRIVATE ${CMAKE_SOURCE_DIR}/gui/include/gui
          ${CMAKE_SOURCE_DIR}/gui/include
          ${CMAKE_SOURCE_DIR}/include
          ${CMAKE_SOURCE_DIR}/resources
          ${CMAKE_SOURCE_DIR}/gui/src/mbtiles
)
target_link_libraries(
  _ios_gui
  PRIVATE ocpn::model-src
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
)
