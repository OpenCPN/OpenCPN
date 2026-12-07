##---------------------------------------------------------------------------
## Author:      Pavel Kalian, Sean D'Epagnier
## Copyright:
## License:     GPLv3+
##
## Invoke with windows libs available in ${PROJECT_SOURCE_DIR}/buildwin/
## After invocation defines:
##    CURL_INCLUDE_DIRS   - headers location
##    CURL_LIBRARIES      - libraries, full path(s).
##    CURL_FOUND          - reflects found or not.
##
## As a side-effect, windows dlls are installed in main build directory.
##---------------------------------------------------------------------------

# configure curl library

if (CURL_FOUND)
    return()
endif ()

if (CMAKE_HOST_WIN32)
  if (NOT EXISTS ${PROJECT_SOURCE_DIR}/cache/buildwin/libcurl.lib)
      message(FATAL_ERROR "Cannot find bundled windows files.")
  endif ()
  add_library(WIN32_LIBCURL SHARED IMPORTED)
  set_target_properties(WIN32_LIBCURL PROPERTIES
      IMPORTED_IMPLIB ${PROJECT_SOURCE_DIR}/cache/buildwin/libcurl.lib
      IMPORTED_LOCATION ${PROJECT_SOURCE_DIR}/cache/buildwin/libcurl.dll
  )

  add_library(WIN32_ZLIB1 SHARED IMPORTED)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    # buildwin/win_deps_x64.bat copies the zlib import library as z.lib; the
    # DLL is libz.dll from vcpkg zlib 1.4, z.dll from older versions.
    set(_zlib_dll ${PROJECT_SOURCE_DIR}/cache/buildwin/libz.dll)
    if (NOT EXISTS ${_zlib_dll})
      set(_zlib_dll ${PROJECT_SOURCE_DIR}/cache/buildwin/z.dll)
    endif ()
    set_target_properties(WIN32_ZLIB1 PROPERTIES
          IMPORTED_IMPLIB ${PROJECT_SOURCE_DIR}/cache/buildwin/z.lib
          IMPORTED_LOCATION ${_zlib_dll}
          )
  else ()
    set_target_properties(WIN32_ZLIB1 PROPERTIES
      IMPORTED_IMPLIB ${PROJECT_SOURCE_DIR}/cache/buildwin/zlib1.lib
      IMPORTED_LOCATION ${PROJECT_SOURCE_DIR}/cache/buildwin/zlib1.dll
    )
  endif ()

  set(CURL_LIBRARIES WIN32_LIBCURL WIN32_ZLIB1)
  set(CURL_INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/cache/buildwin/include)
  set(CURL_FOUND 1)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    install(
            FILES
            "${CMAKE_SOURCE_DIR}/cache/buildwin/curl-ca-bundle.crt"
            "${CMAKE_SOURCE_DIR}/cache/buildwin/libcurl.dll"
            DESTINATION "."
    )
  else ()
  install(
    FILES
      "${CMAKE_SOURCE_DIR}/cache/buildwin/curl-ca-bundle.crt"
      "${CMAKE_SOURCE_DIR}/cache/buildwin/libeay32.dll"
      "${CMAKE_SOURCE_DIR}/cache/buildwin/ssleay32.dll"
	    "${CMAKE_SOURCE_DIR}/cache/buildwin/libcurl.dll"
    DESTINATION "."
    )
  endif()

endif ()

if (UNIX)
  find_package(CURL REQUIRED)
endif()
