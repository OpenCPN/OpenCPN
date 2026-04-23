#
# For armhf and arm64: Download precompiled libraries and set up
# linking
# Also setup preprocessor definitions
#
cmake_minimum_required(VERSION 3.1)

set(CMAKE_SKIP_RPATH true)

# Make sure we have downloaded and unpacked master.zip
set(
  OCPN_ANDROID_CACHEDIR "${CMAKE_SOURCE_DIR}/cache"
  CACHE STRING "Build download area"
)
set(_master_base ${OCPN_ANDROID_CACHEDIR}/OCPNAndroidCoreBuildSupport)
message(STATUS "Android Build support file base:  ${OCPN_ANDROID_CACHEDIR}/OCPNAndroidCoreBuildSupport")


if (FALSE) #(NOT EXISTS ${OCPN_ANDROID_CACHEDIR}/support.zip)
  file(
    DOWNLOAD
      https://github.com/bdbcat/OCPNAndroidCoreBuildSupport/releases/download/v1.2/OCPNAndroidCoreBuildSupport.zip
      ${OCPN_ANDROID_CACHEDIR}/support.zip
#    EXPECTED_HASH
#      SHA256=ac36afaf4f026e9b2624a963f5356f5b1fb2c45dec1134209333a8b46fb05ca0
    SHOW_PROGRESS
  )
endif ()
if (FALSE) #(NOT EXISTS ${_master_base})
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E tar -xzf ${OCPN_ANDROID_CACHEDIR}/support.zip
    WORKING_DIRECTORY "${OCPN_ANDROID_CACHEDIR}"
  )
endif ()


# Setup directories and libraries
if ("${OCPN_TARGET_TUPLE}" MATCHES "Android-arm64")

  # point to wx/setup.h location
  set( _wx_setup
    /home/dsr/Projects/wxqt/wxWidgets/build_android_gles2_release_64_515_27_static/lib/wx/include/arm-linux-androideabi-qt-unicode-static-3.1
  )


  set(_qt_include  /home/dsr/Qt/5.15.16-android-arm64/include) #/home/dsr/Projects/qt5/build_arm64_26_16k/qtbase/include)
  set(_qtlibs  /home/dsr/Qt/5.15.16-android-arm64/lib) #home/dsr/Projects/qt5/build_arm64_26_16k/qtbase/lib)
  set(Qt_Base /home/dsr/Qt/5.15.16-android-arm64) #/home/dsr/Projects/qt5)
  #set(Qt_Build build_arm64_26_16k/qtbase)

  set(_wxlibs  /home/dsr/Projects/wxqt/wxWidgets/build_android_gles2_release_64_515_27_static/lib)

  set(openssl_include ${_master_base}/openssl/arm64/include)

  target_link_libraries(${PACKAGE_NAME} PRIVATE
          ${_qtlibs}/libQt5Core_arm64-v8a.so
          ${_qtlibs}/libQt5OpenGL_arm64-v8a.so
          ${_qtlibs}/libQt5Widgets_arm64-v8a.so
          ${_qtlibs}/libQt5Gui_arm64-v8a.so
          ${_qtlibs}/libQt5AndroidExtras_arm64-v8a.so
          )
  # if cmake > 3.12
  #target_link_options(${PACKAGE_NAME} PRIVATE
  #        "-Wl,-z,max-page-size=16384"
  #        "-Wl,-z,common-page-size=16384"
  #        )
  set(CMAKE_SHARED_LINKER_FLAGS
          "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384"
          )
else ()
  file(GLOB _wx_setup
    ${_master_base}/wxWidgets/libs/armhf/lib/wx/include/arm-linux-*-static-*
  )
  set(_qt_include ${_master_base}/qt5/build_arm32_19_O3/qtbase/include)
  set(_qtlibs  ${_master_base}/qt5/build_arm32_19_O3/qtbase/lib)
  set(_wxlibs  ${_master_base}/wxWidgets/libs/armhf/lib)
  set(Qt_Base ${_master_base}/qt5)
  set(Qt_Build build_arm32_19_O3/qtbase)
  set(openssl_include ${_master_base}/openssl/armhf/include)

  target_link_libraries(${PACKAGE_NAME} PRIVATE
          ${_qtlibs}/libQt5Core.so
          ${_qtlibs}/libQt5OpenGL.so
          ${_qtlibs}/libQt5Widgets.so
          ${_qtlibs}/libQt5Gui.so
          ${_qtlibs}/libQt5AndroidExtras.so
          )

endif ()

message(STATUS "Android Build wx include directories: support file base:  ${_wx_setup}")

include_directories(
  ${base_include}
  ${_qt_include}
  ${_qt_include}/QtWidgets
  ${_qt_include}/QtCore
  ${_qt_include}/QtGui
  ${_qt_include}/QtOpenGL
  ${_qt_include}/QtTest
  ${_master_base}/wxWidgets/include/
  ${_wx_setup}
)

set(_all_wx_libs
    # Link order is critical to avoid circular dependencies
    ${_wxlibs}/libwx_qtu_html-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_baseu_xml-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_qtu_qa-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_qtu_adv-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_qtu_core-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_baseu-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_qtu_aui-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwxexpat-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwxregexu-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwxjpeg-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwxpng-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_qtu_gl-3.1-arm-linux-androideabi.a
    ${_wxlibs}/libwx_baseu_net-3.1-arm-linux-androideabi.a
)
target_link_libraries(${PACKAGE_NAME} PRIVATE ${_all_wx_libs})

if ("${OCPN_TARGET_TUPLE}" MATCHES "Android-armhf")
  target_link_libraries(${PACKAGE_NAME} PRIVATE "${CMAKE_SOURCE_DIR}/buildandroid/ndk/linux-atomic.o")
endif ()

add_compile_definitions(
  __WXQT__
  __OCPN__ANDROID__
  ocpnUSE_GLES
  ocpnUSE_GL
  USE_ANDROID_GLES2
  USE_GLSL
  USE_GLU_TESS
)

set(OPENGLES_FOUND "YES")
set(OPENGL_FOUND "YES")
set(USE_GLES2 ON )

set(ANDROID_WX_INCLUDES ${_wx_setup})
set(ANDROID_WX_LIBS ${_all_wx_libs})

#if (NOT CMAKE_BUILD_TYPE STREQUAL Debug)
#  string(APPEND CMAKE_SHARED_LINKER_FLAGS " -s")
#endif ()
