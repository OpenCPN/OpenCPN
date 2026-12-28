#
# For armhf and arm64: Download precompiled libraries and set up
# linking
# Also setup preprocessor definitions
#
cmake_minimum_required(VERSION 3.1)

#------------------------------------------------------------------
# Normalize Qt 5.15 Android library names.
#
# Qt produces the ARM64 libraries with an "_arm64-v8a" suffix in both
# their filenames and ELF DT_SONAME/DT_NEEDED entries. Normalize these
# names for the application package.
#
# This is intentionally idempotent. Once the libraries have been
# patched and renamed, subsequent builds do nothing.

function(normalize_qt_android_abi abi qt_lib_dir)
  message(STATUS "Checking Qt Android library names")

  set(QT_PATCH_NEEDED FALSE)
  set(abi_suffix "_${abi}")

  # Check whether ABI-suffixed libraries need normalization.
  foreach(lib ${QT_ANDROID_LIBS})
    if(EXISTS "${qt_lib_dir}/${lib}${abi_suffix}.so")
      set(QT_PATCH_NEEDED TRUE)
    endif()
  endforeach()

  foreach(plugin ${QT_ANDROID_PLUGIN_LIBS})
    if(EXISTS "${plugin}${abi_suffix}.so")
      set(QT_PATCH_NEEDED TRUE)
    endif()
  endforeach()

  if(NOT QT_PATCH_NEEDED)
    return()
  endif()

  message(STATUS "   Patch needed TRUE")

  find_program(PATCHELF patchelf)
  if(NOT PATCHELF)
    message(FATAL_ERROR "patchelf is required to normalize Qt Android libraries")
  endif()

  # Set library SONAMEs.
  foreach(lib ${QT_ANDROID_LIBS})
    set(lib_file "${qt_lib_dir}/${lib}${abi_suffix}.so")
    if(EXISTS "${lib_file}")
      execute_process(
              COMMAND ${PATCHELF} --set-soname "${lib}.so" "${lib_file}"
              RESULT_VARIABLE result
      )
      if(NOT result EQUAL 0)
        message(FATAL_ERROR "patchelf failed on ${lib_file}")
      endif()
    endif()
  endforeach()

  # Set plugin SONAMEs.
  set(plugin_sonames
          "libplugins_platforms_qtforandroid"
          "libplugins_styles_qandroidstyle"
          )

  foreach(plugin ${QT_ANDROID_PLUGIN_LIBS})
    set(plugin_file "${plugin}")
    if(EXISTS "${plugin_file}")
      get_filename_component(plugin_name "${plugin}" NAME)
      string(REGEX REPLACE "_${abi}" "" plugin_name "${plugin_name}")
      get_filename_component(plugin_base "${plugin_name}" NAME_WE)

      execute_process(
              COMMAND ${PATCHELF} --set-soname "${plugin_base}.so" "${plugin_file}"
              RESULT_VARIABLE result
      )
      if(NOT result EQUAL 0)
        message(FATAL_ERROR "patchelf failed on ${plugin_file}")
      endif()
    endif()
  endforeach()

  # Normalize DT_NEEDED references in Qt libraries.
  foreach(lib ${QT_ANDROID_LIBS})
    set(lib_file "${qt_lib_dir}/${lib}${abi_suffix}.so")
    if(EXISTS "${lib_file}")
      foreach(dep ${QT_ANDROID_LIBS})
        execute_process(
                COMMAND ${PATCHELF} --replace-needed
                "${dep}${abi_suffix}.so" "${dep}.so" "${lib_file}"
                RESULT_VARIABLE result
        )
        if(NOT result EQUAL 0)
          message(FATAL_ERROR "patchelf failed updating dependencies in ${lib_file}")
        endif()
      endforeach()
    endif()
  endforeach()

  # Normalize DT_NEEDED references in plugins.
  foreach(plugin ${QT_ANDROID_PLUGIN_LIBS})
    set(plugin_file "${plugin}")
    if(EXISTS "${plugin_file}")
      foreach(dep ${QT_ANDROID_LIBS})
        execute_process(
                COMMAND ${PATCHELF} --replace-needed
                "${dep}${abi_suffix}.so" "${dep}.so" "${plugin_file}"
                RESULT_VARIABLE result
        )
        if(NOT result EQUAL 0)
          message(FATAL_ERROR "patchelf failed updating dependencies in ${plugin_file}")
        endif()
      endforeach()
    endif()
  endforeach()

  # Rename Qt libraries.
  foreach(lib ${QT_ANDROID_LIBS})
    set(src "${qt_lib_dir}/${lib}${abi_suffix}.so")
    set(dst "${qt_lib_dir}/${lib}.so")
    if(EXISTS "${src}")
      file(RENAME "${src}" "${dst}")
    endif()
  endforeach()

  # Rename plugins.
  foreach(plugin ${QT_ANDROID_PLUGIN_LIBS})
    string(REGEX REPLACE "_${abi}\\.so$" ".so" dst "${plugin}")
    if(EXISTS "${plugin}")
      file(RENAME "${plugin}" "${dst}")
    endif()
  endforeach()

endfunction()

set(CMAKE_SKIP_RPATH true)

# Make sure we have downloaded and unpacked master.zip
set(
  OCPN_ANDROID_CACHEDIR "${CMAKE_SOURCE_DIR}/cache_515"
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



set(QT_ANDROID_LIBS
        libQt5Core
        libQt5OpenGL
        libQt5Widgets
        libQt5Gui
        libQt5AndroidExtras
        )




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

  set(Qt_Base /home/dsr/Qt/5.15.16-android-arm64)
  set(_qtlibsdir "${Qt_Base}/lib")

  # if cmake > 3.12
  #target_link_options(${PACKAGE_NAME} PRIVATE
  #        "-Wl,-z,max-page-size=16384"
  #        "-Wl,-z,common-page-size=16384"
  #        )
  set(CMAKE_SHARED_LINKER_FLAGS
          "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384"
          )

  set(QT_ANDROID_PLUGIN_LIBS
          "${Qt_Base}/plugins/platforms/libplugins_platforms_qtforandroid_arm64-v8a.so"
          "${Qt_Base}/plugins/styles/libplugins_styles_qandroidstyle_arm64-v8a.so"
          )

  normalize_qt_android_abi("arm64-v8a"  "${_qtlibsdir}")

else ()
  # point to wx/setup.h location
  set( _wx_setup
          /home/dsr/Projects/wxqt/wxWidgets/build_android_gles2_release_32_515_27_static/lib/wx/include/arm-linux-androideabi-qt-unicode-static-3.1
          )
  set(_qt_include  /home/dsr/Qt/5.15.16-android-arm32/include) #/home/dsr/Projects/qt5/build_arm64_26_16k/qtbase/include)
  #set(Qt_Build build_arm64_26_16k/qtbase)

  set(_wxlibs  /home/dsr/Projects/wxqt/wxWidgets/build_android_gles2_release_32_515_27_static/lib)
  set(openssl_include ${_master_base}/openssl/arm32/include)

  set(Qt_Base /home/dsr/Qt/5.15.16-android-arm32)
  set(_qtlibsdir "${Qt_Base}/lib")

  set(QT_ANDROID_PLUGIN_LIBS
          "${Qt_Base}/plugins/platforms/libplugins_platforms_qtforandroid_armeabi-v7a.so"
          "${Qt_Base}/plugins/styles/libplugins_styles_qandroidstyle_armeabi-v7a.so"
          )
  normalize_qt_android_abi("armeabi-v7a" "${_qtlibsdir}")
endif ()

target_link_libraries(${PACKAGE_NAME} PRIVATE
        ${_qtlibsdir}/libQt5Core.so
        ${_qtlibsdir}/libQt5OpenGL.so
        ${_qtlibsdir}/libQt5Widgets.so
        ${_qtlibsdir}/libQt5Gui.so
        ${_qtlibsdir}/libQt5AndroidExtras.so
        )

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

#if ("${OCPN_TARGET_TUPLE}" MATCHES "Android-arm64")
#  set(CMAKE_SHARED_LINKER_FLAGS
#        "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384"
#        )
#endif()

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
