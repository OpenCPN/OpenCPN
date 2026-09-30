#
# For armhf and arm64: Download precompiled libraries and set up
# linking
# Also setup preprocessor definitions
#
cmake_minimum_required(VERSION 3.1)

set(CMAKE_SKIP_RPATH true)

# Make sure we have downloaded and unpacked master.zip
set(
  OCPN_ANDROID_CACHEDIR "${CMAKE_SOURCE_DIR}/cache515"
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

set(Qt_Base /home/dsr/Qt/5.15.16-android-arm64) #/home/dsr/Projects/qt5)
set(_qtlibs  /home/dsr/Qt/5.15.16-android-arm64/lib) #home/dsr/Projects/qt5/build_arm64_26_16k/qtbase/lib)
message(STATUS "Checking Qt Android library names")

#------------------------------------------------------------------
# Normalize Qt 5.15 Android library names.
#
# Qt produces the ARM64 libraries with an "_arm64-v8a" suffix in both
# their filenames and ELF DT_SONAME/DT_NEEDED entries. Normalize these
# names for the application package.
#
# This is intentionally idempotent. Once the libraries have been
# patched and renamed, subsequent builds do nothing.

set(QT_ANDROID_LIBS
        libQt5Core
        libQt5OpenGL
        libQt5Widgets
        libQt5Gui
        libQt5AndroidExtras
        )

set(QT_ANDROID_PLUGIN_LIBS
        "${Qt_Base}/plugins/platforms/libplugins_platforms_qtforandroid_arm64-v8a.so"
        "${Qt_Base}/plugins/styles/libplugins_styles_qandroidstyle_arm64-v8a.so"
        )

set(QT_PATCH_NEEDED FALSE)

# Check the five Qt libraries.
foreach(lib IN LISTS QT_ANDROID_LIBS)
  if(EXISTS "${_qtlibs}/${lib}_arm64-v8a.so")
    set(QT_PATCH_NEEDED TRUE)
  endif()
endforeach()

# Check the two Qt plugins.
foreach(file IN LISTS QT_ANDROID_PLUGIN_LIBS)
  if(EXISTS "${file}")
    set(QT_PATCH_NEEDED TRUE)
  endif()
endforeach()

if(QT_PATCH_NEEDED)

  find_program(PATCHELF_EXECUTABLE patchelf)

  if(NOT PATCHELF_EXECUTABLE)
    message(FATAL_ERROR
            "patchelf is required to normalize Qt Android library names")
  endif()

  message(STATUS "Normalizing Qt Android library names")

  # Fix DT_SONAME in the five Qt libraries.
  foreach(lib IN LISTS QT_ANDROID_LIBS)
    set(file "${_qtlibs}/${lib}_arm64-v8a.so")

    if(EXISTS "${file}")
      execute_process(
              COMMAND
              "${PATCHELF_EXECUTABLE}"
              --set-soname "${lib}.so"
              "${file}"
              RESULT_VARIABLE result
      )

      if(NOT result EQUAL 0)
        message(FATAL_ERROR
                "patchelf failed setting SONAME on ${file}")
      endif()
    endif()
  endforeach()

  # Fix DT_SONAME in the two Qt plugins.
  execute_process(
          COMMAND
          "${PATCHELF_EXECUTABLE}"
          --set-soname
          "libplugins_platforms_qtforandroid.so"
          "${Qt_Base}/plugins/platforms/libplugins_platforms_qtforandroid_arm64-v8a.so"
          RESULT_VARIABLE result
  )

  if(NOT result EQUAL 0)
    message(FATAL_ERROR
            "patchelf failed setting SONAME on qtforandroid plugin")
  endif()

  execute_process(
          COMMAND
          "${PATCHELF_EXECUTABLE}"
          --set-soname
          "libplugins_styles_qandroidstyle.so"
          "${Qt_Base}/plugins/styles/libplugins_styles_qandroidstyle_arm64-v8a.so"
          RESULT_VARIABLE result
  )

  if(NOT result EQUAL 0)
    message(FATAL_ERROR
            "patchelf failed setting SONAME on qandroidstyle plugin")
  endif()

  # Fix DT_NEEDED references to the five Qt libraries.
  foreach(lib IN LISTS QT_ANDROID_LIBS)

    # First the five Qt libraries themselves.
    foreach(dep IN LISTS QT_ANDROID_LIBS)
      set(file "${_qtlibs}/${lib}_arm64-v8a.so")

      if(EXISTS "${file}")
        execute_process(
                COMMAND
                "${PATCHELF_EXECUTABLE}"
                --replace-needed
                "${dep}_arm64-v8a.so"
                "${dep}.so"
                "${file}"
                RESULT_VARIABLE result
        )

        if(NOT result EQUAL 0)
          message(FATAL_ERROR
                  "patchelf failed replacing ${dep} in ${file}")
        endif()
      endif()
    endforeach()

  endforeach()

  # The plugins can also have Qt DT_NEEDED entries.
  foreach(file IN LISTS QT_ANDROID_PLUGIN_LIBS)
    if(EXISTS "${file}")
      foreach(dep IN LISTS QT_ANDROID_LIBS)
        execute_process(
                COMMAND
                "${PATCHELF_EXECUTABLE}"
                --replace-needed
                "${dep}_arm64-v8a.so"
                "${dep}.so"
                "${file}"
                RESULT_VARIABLE result
        )

        if(NOT result EQUAL 0)
          message(FATAL_ERROR
                  "patchelf failed replacing ${dep} in ${file}")
        endif()
      endforeach()
    endif()
  endforeach()

  # Rename the five Qt libraries.
  foreach(lib IN LISTS QT_ANDROID_LIBS)
    set(old "${_qtlibs}/${lib}_arm64-v8a.so")
    set(new "${_qtlibs}/${lib}.so")

    if(EXISTS "${old}")
      file(RENAME "${old}" "${new}")
    endif()
  endforeach()

  # Rename the two plugins in their existing directories.
  file(RENAME
          "${Qt_Base}/plugins/platforms/libplugins_platforms_qtforandroid_arm64-v8a.so"
          "${Qt_Base}/plugins/platforms/libplugins_platforms_qtforandroid.so"
          )

  file(RENAME
          "${Qt_Base}/plugins/styles/libplugins_styles_qandroidstyle_arm64-v8a.so"
          "${Qt_Base}/plugins/styles/libplugins_styles_qandroidstyle.so"
          )

endif()
#------------------------------------------------------------

# Setup directories and libraries
if ("${OCPN_TARGET_TUPLE}" MATCHES "Android-arm64")

  # point to wx/setup.h location
  set( _wx_setup
    /home/dsr/Projects/wxqt/wxWidgets/build_android_gles2_release_64_515_27_static/lib/wx/include/arm-linux-androideabi-qt-unicode-static-3.1
  )


  set(_qt_include  /home/dsr/Qt/5.15.16-android-arm64/include) #/home/dsr/Projects/qt5/build_arm64_26_16k/qtbase/include)
  #set(Qt_Build build_arm64_26_16k/qtbase)

  set(_wxlibs  /home/dsr/Projects/wxqt/wxWidgets/build_android_gles2_release_64_515_27_static/lib)

  set(openssl_include ${_master_base}/openssl/arm64/include)

  target_link_libraries(${PACKAGE_NAME} PRIVATE
          ${_qtlibs}/libQt5Core.so
          ${_qtlibs}/libQt5OpenGL.so
          ${_qtlibs}/libQt5Widgets.so
          ${_qtlibs}/libQt5Gui.so
          ${_qtlibs}/libQt5AndroidExtras.so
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

if ("${OCPN_TARGET_TUPLE}" MATCHES "Android-arm64")
  set(CMAKE_SHARED_LINKER_FLAGS
        "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384"
        )
endif()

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
