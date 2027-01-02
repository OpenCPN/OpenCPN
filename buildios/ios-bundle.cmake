#[[
Shared data and translations in the iOS app bundle, included from
buildios/ios.cmake.

The data goes to SharedSupport/ in the bundle, as in the macOS bundle; the
iOS platform code looks for it there (BasePlatform::GetSharedDataDir()).
There is no install step on iOS, so the files are added to the app target as
bundle resources.
#]]

function (_ios_bundle_files target location)
  foreach (_file ${ARGN})
    if (NOT IS_ABSOLUTE "${_file}")
      set(_file "${CMAKE_SOURCE_DIR}/${_file}")
    endif ()
    if (NOT EXISTS "${_file}")
      message(FATAL_ERROR "iOS bundle: ${_file} not found")
    endif ()
    if (NOT IS_DIRECTORY "${_file}")
      set_source_files_properties(
        "${_file}" PROPERTIES MACOSX_PACKAGE_LOCATION "${location}"
      )
      target_sources(${target} PRIVATE "${_file}")
    endif ()
  endforeach ()
endfunction ()

function (ios_bundle_data target)
  set(_src "${CMAKE_SOURCE_DIR}")
  file(GLOB _gshhs "${_src}/data/gshhs/*")
  file(GLOB _basemap "${_src}/data/basemap_shp/basemap_*")
  file(GLOB _s57data "${_src}/data/s57data/*")
  file(GLOB _filters "${_src}/data/filters/*.json")
  file(GLOB _tcdata "${_src}/data/tcdata/*")
  file(GLOB _sounds "${_src}/data/sounds/*")
  file(GLOB _configs "${_src}/data/configs/*")
  file(GLOB _plugin_icons "${_src}/plugins/icons/*")
  _ios_bundle_files(${target} SharedSupport/gshhs ${_gshhs})
  _ios_bundle_files(${target} SharedSupport/basemap_shp ${_basemap})
  _ios_bundle_files(${target} SharedSupport/ssfndata data/ssfn/FreeSans.sfn)
  _ios_bundle_files(${target} SharedSupport/s57data ${_s57data})
  _ios_bundle_files(${target} SharedSupport/filters ${_filters})
  _ios_bundle_files(${target} SharedSupport/tcdata ${_tcdata})
  _ios_bundle_files(${target} SharedSupport/sounds ${_sounds})
  _ios_bundle_files(${target} SharedSupport/configs ${_configs})
  _ios_bundle_files(${target} SharedSupport/uidata/plugins ${_plugin_icons})
  _ios_bundle_files(
    ${target}
    SharedSupport
    data/license.html
    data/authors.html
    data/opencpn.png
    data/ocpn-plugins.xml
    data/license.txt
    data/CoC-909_2013-InlandECDIS_20170308s.pdf
    data/CoC-1973_2018-InlandECDIS_20220912.pdf
  )
  _ios_bundle_files(${target} SharedSupport/doc data/doc/help_web.html)

  # The uiData list of the top level CMakeLists.txt
  _ios_bundle_files(
    ${target}
    SharedSupport/uidata
    resources/bitmaps/styles.xml
    resources/bitmaps/toolicons_journeyman.png
    resources/bitmaps/toolicons_journeyman_flat.png
    resources/bitmaps/toolicons_traditional.png
    resources/bitmaps/iconRMinus.png
    resources/bitmaps/iconRPlus.png
    resources/bitmaps/iconMinimum.png
    resources/bitmaps/iconStandard.png
    resources/bitmaps/iconUserStd.png
    resources/bitmaps/iconAll.png
    resources/bitmaps/DragHandle.svg
    resources/bitmaps/eye.svg
    resources/bitmaps/eyex.svg
    resources/bitmaps/eyeGray.svg
    resources/bitmaps/iENC_All.svg
    resources/bitmaps/iENC_Minimum.svg
    resources/bitmaps/iENC_Standard.svg
    resources/bitmaps/iENC_UserStd.svg
    resources/bitmaps/iENC_RPlus.svg
    resources/bitmaps/iENC_RMinus.svg
    resources/bitmaps/package-x-generic.png
    resources/bitmaps/plus.svg
  )
  foreach (_style traditional journeyman journeyman_flat MUI_flat markicons)
    file(GLOB _svgs "${_src}/data/svg/${_style}/*")
    _ios_bundle_files(${target} SharedSupport/uidata/${_style} ${_svgs})
  endforeach ()
endfunction ()

# opencpn.mo from po/ and wxstd-3.3.mo from the wxWidgets installation, in
# SharedSupport/locale/<language>/LC_MESSAGES, where the iOS platform code
# looks for them. Languages and folder names as in the top level
# CMakeLists.txt.
function (ios_bundle_translations target)
  find_program(_ios_msgfmt msgfmt HINTS /opt/homebrew/bin /usr/local/bin)
  if (NOT _ios_msgfmt)
    message(WARNING "msgfmt not found: no translations in the app")
    return()
  endif ()
  set(_langs
      cs_CZ:cs
      da_DK:da
      de_DE:de
      es_ES:es
      fr_FR:fr
      it_IT:it
      nl_NL:nl
      pl_PL:pl
      ru_RU:ru
      sv_SE:sv
      et_EE:et
      pt_PT:pt_PT
      pt_BR:pt_BR
      nb_NO:nb_NO
      tr_TR:tr_TR
      fi_FI:fi_FI
      el_GR:el_GR
      zh_TW:zh_TW
      zh_CN:zh_CN
      hu_HU:hu_HU
      gl_ES:gl_ES
      ca_ES:ca_ES
      ar_SA:ar_SA
      ja_JP:ja_JP
      vi_VN:vi_VN
      he_IL:he_IL
      en_GB:en_GB
  )
  set(_wx_locale "${wxWidgets_DIR}/../../../share/locale")
  foreach (_pair ${_langs})
    string(REPLACE ":" ";" _pair "${_pair}")
    list(GET _pair 0 _po)
    list(GET _pair 1 _lang)
    set(_in "${CMAKE_SOURCE_DIR}/po/opencpn_${_po}.po")
    if (NOT EXISTS "${_in}")
      continue()
    endif ()
    set(_dir "${CMAKE_BINARY_DIR}/ios-locale/${_lang}")
    set(_out "${_dir}/opencpn.mo")
    add_custom_command(
      OUTPUT "${_out}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${_dir}"
      COMMAND "${_ios_msgfmt}" --check -o "${_out}" "${_in}"
      DEPENDS "${_in}"
      COMMENT "opencpn.mo ${_lang}"
    )
    set_source_files_properties(
      "${_out}" PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION
                                          "SharedSupport/locale/${_lang}/LC_MESSAGES"
    )
    target_sources(${target} PRIVATE "${_out}")
    # opencpn-<plugin>.mo for the plugins linked into the app (IOS_PLUGINS),
    # the catalog names they ask for.
    foreach (_pi ${IOS_PLUGINS})
      set(_pi_in "${CMAKE_SOURCE_DIR}/plugins/${_pi}/po/${_po}.po")
      if (NOT EXISTS "${_pi_in}")
        continue()
      endif ()
      set(_pi_out "${_dir}/opencpn-${_pi}.mo")
      add_custom_command(
        OUTPUT "${_pi_out}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_dir}"
        COMMAND "${_ios_msgfmt}" --check -o "${_pi_out}" "${_pi_in}"
        DEPENDS "${_pi_in}"
        COMMENT "opencpn-${_pi}.mo ${_lang}"
      )
      set_source_files_properties(
        "${_pi_out}"
        PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION
                                  "SharedSupport/locale/${_lang}/LC_MESSAGES"
      )
      target_sources(${target} PRIVATE "${_pi_out}")
    endforeach ()
    # wxWidgets' own texts; the wx catalogs use the language without country
    # for most languages.
    string(REGEX REPLACE "_.*" "" _short "${_lang}")
    foreach (_cand "${_lang}" "${_short}")
      set(_wxmo "${_wx_locale}/${_cand}/LC_MESSAGES/wxstd-3.3.mo")
      if (EXISTS "${_wxmo}")
        get_filename_component(_wxmo "${_wxmo}" ABSOLUTE)
        set_source_files_properties(
          "${_wxmo}" PROPERTIES MACOSX_PACKAGE_LOCATION
                                "SharedSupport/locale/${_lang}/LC_MESSAGES"
        )
        target_sources(${target} PRIVATE "${_wxmo}")
        break()
      endif ()
    endforeach ()
  endforeach ()
endfunction ()
