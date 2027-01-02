#[[
The system plugins chartdldr_pi, dashboard_pi, grib_pi and wmm_pi linked
into the iOS app, included from buildios/ios.cmake.

On iOS the plugins are linked into the app instead of loaded as libraries,
and wxWidgets is linked statically into the app. Each plugin is built as a
static library and partially linked (ld -r) into one object file in which
only its create_pi() and destroy_pi() stay visible, renamed to
<plugin>_create_pi() and <plugin>_destroy_pi(). This keeps the plugins'
own copies of shared code (pi_ocpndc, pi_shaders and friends in grib_pi
and wmm_pi, nmea0183 in dashboard_pi) apart. ios/builtin_plugins.cpp
registers the functions with RegisterBuiltinPlugin()
(model/builtin_plugins.h).

The sources are found with globs, so new upstream files are built too;
platform files the iOS build cannot use are excluded by name below.

The plugins include GLES2/gl2.h or GL/glew.h; buildios/plugin-include maps
both to Qt's OpenGL ES headers, as the core does on iOS.

Sets IOS_PLUGIN_OBJECTS (the object files) and IOS_PLUGIN_LIBS (the
libraries they need) for the app target, and ios_bundle_plugin_data().
]]

set(IOS_PLUGINS chartdldr_pi dashboard_pi grib_pi wmm_pi)
set(IOS_PLUGIN_OBJECTS "")
set(IOS_PLUGIN_LIBS "")
set(_pi_dir "${CMAKE_SOURCE_DIR}/plugins")

if (CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
  set(_pi_min_version
      "-mios-simulator-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}"
  )
else ()
  set(_pi_min_version "-miphoneos-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
endif ()
set(_pi_arch_flags "")
foreach (_arch ${CMAKE_OSX_ARCHITECTURES})
  list(APPEND _pi_arch_flags -arch ${_arch})
endforeach ()

# version.h and wxWTranslateCatalog.h from the templates in the plugin's
# cmake/ directory, with the version from its CMakeLists.txt.
function (_ios_plugin_headers name out_dir)
  file(STRINGS "${_pi_dir}/${name}/CMakeLists.txt" _lines
       REGEX "^set\\(VERSION_"
  )
  set_property(
    DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                              "${_pi_dir}/${name}/CMakeLists.txt"
  )
  foreach (_line ${_lines})
    if (_line MATCHES "set\\((VERSION_[A-Z]+) \"([^\"]*)\"\\)")
      set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif ()
  endforeach ()
  set(PROJECT_NAME ${name})
  foreach (_header version.h wxWTranslateCatalog.h)
    if (EXISTS "${_pi_dir}/${name}/cmake/${_header}.in")
      configure_file(
        "${_pi_dir}/${name}/cmake/${_header}.in" "${out_dir}/${_header}"
      )
    endif ()
  endforeach ()
endfunction ()

# _ios_static_plugin(<name> SOURCES ... [INCLUDES ...] [DEFINES ...]
#                    [LINK ...])
function (_ios_static_plugin name)
  cmake_parse_arguments(_P "" "" "SOURCES;INCLUDES;DEFINES;LINK" ${ARGN})
  set(_gen "${CMAKE_BINARY_DIR}/ios-plugins/${name}")
  _ios_plugin_headers(${name} "${_gen}")

  set(_lib "_ios_${name}")
  add_library(${_lib} STATIC ${_P_SOURCES})
  target_include_directories(
    ${_lib} BEFORE
    PRIVATE ${_P_INCLUDES}
            "${_gen}"
            ${CMAKE_CURRENT_LIST_DIR}/plugin-include
            ${CMAKE_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/gui/include
            ${CMAKE_SOURCE_DIR}/model/include
            ${CMAKE_SOURCE_DIR}/resources
  )
  target_compile_definitions(
    ${_lib} PRIVATE create_pi=${name}_create_pi destroy_pi=${name}_destroy_pi
                    ${_P_DEFINES}
  )
  target_compile_options(
    ${_lib} PRIVATE -Wno-overloaded-virtual -Wno-unknown-pragmas
                    -Wno-unused-variable
  )
  target_link_libraries(
    ${_lib} PRIVATE ocpn::gl-headers ocpn::manual nlohmann::json ${_P_LINK}
  )

  set(_obj "${CMAKE_BINARY_DIR}/ios-plugins/${name}.o")
  add_custom_command(
    OUTPUT "${_obj}"
    COMMAND
      "${CMAKE_CXX_COMPILER}" ${_pi_arch_flags} -isysroot "${CMAKE_OSX_SYSROOT}"
      ${_pi_min_version} -r -nostdlib "-Wl,-force_load,$<TARGET_FILE:${_lib}>"
      "-Wl,-exported_symbol,_${name}_create_pi"
      "-Wl,-exported_symbol,_${name}_destroy_pi" -o "${_obj}"
    DEPENDS ${_lib}
    COMMENT "Linking plugin ${name} into one object"
    VERBATIM
  )
  set_source_files_properties(
    "${_obj}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE
  )
  set(IOS_PLUGIN_OBJECTS ${IOS_PLUGIN_OBJECTS} "${_obj}" PARENT_SCOPE)
  set(IOS_PLUGIN_LIBS ${IOS_PLUGIN_LIBS} ${_P_LINK} PARENT_SCOPE)
endfunction ()

# chartdldr_pi, unpacking with the bundled unarr as on Android.
file(GLOB _chartdldr_src CONFIGURE_DEPENDS "${_pi_dir}/chartdldr_pi/src/*.cpp")
list(FILTER _chartdldr_src EXCLUDE REGEX "/(android_support|pugixml)\\.cpp$")
file(GLOB_RECURSE _unarr_src CONFIGURE_DEPENDS
     "${_pi_dir}/chartdldr_pi/src/unarr/*.c"
)
_ios_static_plugin(
  chartdldr_pi
  SOURCES ${_chartdldr_src} ${_unarr_src}
  INCLUDES "${_pi_dir}/chartdldr_pi/src" "${_pi_dir}/chartdldr_pi/src/unarr"
  DEFINES _FILE_OFFSET_BITS=64 HAVE_ZLIB HAVE_BZIP2
  LINK ocpn::nmea0183
)

# dashboard_pi
file(GLOB _dashboard_src CONFIGURE_DEPENDS
     "${_pi_dir}/dashboard_pi/src/*.cpp"
     "${_pi_dir}/dashboard_pi/src/nmea0183/*.cpp"
)
_ios_static_plugin(
  dashboard_pi
  SOURCES ${_dashboard_src}
  INCLUDES "${_pi_dir}/dashboard_pi/src" "${_pi_dir}/dashboard_pi/src/nmea0183"
  LINK ocpn::N2KParser
)

# grib_pi
add_subdirectory(
  "${_pi_dir}/grib_pi/libs/jasper" "${CMAKE_BINARY_DIR}/ios-plugins/jasper"
)
add_subdirectory(
  "${_pi_dir}/grib_pi/libs/libaec" "${CMAKE_BINARY_DIR}/ios-plugins/libaec"
)
file(GLOB _grib_src CONFIGURE_DEPENDS "${_pi_dir}/grib_pi/src/*.cpp")
list(FILTER _grib_src EXCLUDE REGEX "/smapi\\.cpp$")
_ios_static_plugin(
  grib_pi
  SOURCES ${_grib_src}
  INCLUDES "${_pi_dir}/grib_pi/src"
  LINK JASPER AEC ocpn::wxjson
)

# wmm_pi
file(GLOB _wmm_src CONFIGURE_DEPENDS
     "${_pi_dir}/wmm_pi/src/*.cpp" "${_pi_dir}/wmm_pi/src/*.c"
)
_ios_static_plugin(
  wmm_pi
  SOURCES ${_wmm_src}
  INCLUDES "${_pi_dir}/wmm_pi/src"
  LINK ocpn::N2KParser GLU_static
)

# The data of each plugin goes to SharedSupport/plugins/<plugin>/data, as in
# the macOS bundle.
function (ios_bundle_plugin_data target)
  foreach (_pi ${IOS_PLUGINS})
    file(GLOB _files "${_pi_dir}/${_pi}/data/*")
    _ios_bundle_files(${target} SharedSupport/plugins/${_pi}/data ${_files})
  endforeach ()
endfunction ()
