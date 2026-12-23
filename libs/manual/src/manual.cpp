
/***************************************************************************
 *   Copyright (C) 2024  Alec Leamas                                       *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 *  \file
 *  Implement manual.h
 */

#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

#include <wx/log.h>
#include <wx/string.h>

#include "manual.h"
#include "manual_dlg.h"
#include "std_filesystem.h"

static const char* const kOnlineRoot = "https://opencpn-manuals.github.io/main";
static const char* const kOnlinePlugroot =
    "https://opencpn-manuals.github.io/main/opencpn-plugins";
static const char* const kWikiRoot =
    "https://opencpn.org/wiki/dokuwiki/doku.php";


static const std::unordered_map<std::string, std::string> kOnlineEntries = {
  {"Toc", "@ONLINE_ROOT@/index.html"},
  {"Chartdldr",
     "@ONLINE_ROOT@/chartdldr/index.html"},
  {"Wmm",  "@ONLINE_ROOT@/wmm/index.html"},
  {"Dashboard", "@ONLINE_ROOT@/dashboard/index.html"},
  {"Grib", "@ONLINE_ROOT@/grib/index.html"},
  {"Hotkeys",
    "@WIKI_ROOT@?id=opencpn:manual_basic:ui_user_interface:keyboard_shortcuts" }
};

static bool replace(std::string& str, const std::string& from,
                    const std::string& to) {
  size_t start_pos = str.find(from);
  if (start_pos == std::string::npos) return false;
  str.replace(start_pos, from.length(), to);
  return true;
}

Manual::Manual(wxWindow* parent, const std::string& path)
    : m_datadir(path), m_parent(parent) {
  auto datadir_path(fs::path(m_datadir) / "data" / "entrypoints.json");
  if (!fs::exists(datadir_path)) {
    wxLogDebug("Manual plugin is not installed");
    return;
  }
  std::ifstream stream(datadir_path.string());
  try {
    m_root = json::parse(stream);
  } catch(json::exception& e) {
    wxLogWarning("Cannot parse entrypoints.json from manual plugin");
  }
}

bool Manual::Launch(const std::string& entrypoint) {
  std::string path;
  try {
    path = m_root[entrypoint].get<std::string>();
  } catch(json::exception& e) {
    wxLogDebug("No usable manual_pi json data");
  }
  if (!path.empty()) {
    replace(path, "@LOCAL_ROOT@", m_datadir);
    if (fs::exists(fs::path(path))) {
      wxLaunchDefaultBrowser(path);
      return true;
    }
  }
  auto found = kOnlineEntries.find(entrypoint);
  if (found == kOnlineEntries.end()) {
    wxLogWarning("Using illegal manual entry point: %s", entrypoint.c_str());
    return false;
  }
  path = found->second;
  replace(path, "@ONLINE_PLUGROOT@", kOnlinePlugroot);
  replace(path, "@ONLINE_ROOT@", kOnlineRoot);
  replace(path, "@WIKI_ROOT@", kWikiRoot);
#ifdef __OCPN__IOS__
  // iOS: the "manual" plugin does not exist on iOS; open the online manual
  // in the default browser directly instead of showing a message about it.
  wxLaunchDefaultBrowser(path);
#else
  ManualDlg dlg(m_parent, path);
  dlg.ShowModal();
#endif
  return true;
}
