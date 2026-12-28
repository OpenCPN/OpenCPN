/**************************************************************************
 *   Copyright (C) 2026 by Xander Burchartz                                *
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
 ***************************************************************************/

/**
 * \file
 *
 * iOS: map saved paths onto the current app bundle and data container.
 *
 * An iOS app gets a new bundle path when it is installed again, and its data
 * container can get a new path then too. A path saved in the configuration
 * file then points into a bundle or container that is gone.
 */

#include <wx/confbase.h>
#include <wx/filefn.h>
#include <wx/string.h>
#include <wx/utils.h>

#include "chartdbs.h"
#include "ios_gui_hooks.h"
#include "model/base_platform.h"

void ocpnios_MapBundleDataPath(wxString& val) {
  // <bundle>.app/SharedSupport/<rest> onto the shared data of this bundle.
  const wxString marker(".app/SharedSupport/");
  const int at = val.Find(marker);
  const wxString& shared = g_BasePlatform->GetSharedDataDir();
  if (at == wxNOT_FOUND || val.StartsWith(shared)) return;
  const wxString new_path = shared + val.Mid(at + marker.length());
  if (wxFileExists(new_path)) val = new_path;
}

bool ocpnios_MapContainerChartDir(wxConfigBase& config, const ArrayOfCDI& dirs,
                                  wxString& dirname, int& nAdjustChartDirs) {
  // .../Containers/Data/Application/<UUID>/<rest>; the current container is
  // the home directory of the app.
  const wxString marker("/Containers/Data/Application/");
  const wxString home = wxGetHomeDir();
  // The container of the previous run, read once; then save the current one.
  static bool s_read = false;
  static wxString s_saved;
  if (!s_read) {
    s_read = true;
    const wxString key("/Settings/iOS/DataContainer");
    config.Read(key, &s_saved);
    const int at = home.Find(marker);
    if (at != wxNOT_FOUND) {
      const wxString now =
          home.Mid(at + marker.length()).BeforeFirst('/').Upper();
      if (now != s_saved) config.Write(key, now);
    }
  }

  wxString path = dirname.BeforeFirst('^');
  const int at = path.Find(marker);
  if (!wxDirExists(path) && at != wxNOT_FOUND) {
    const wxString tail = path.Mid(at + marker.length());
    const wxString rest = tail.AfterFirst('/');
    const wxString new_path = home + "/" + rest;
    // Only the app's own earlier container: a directory in the container of
    // another app stays as it is.
    const bool own =
        s_saved.empty() || tail.BeforeFirst('/').Upper() == s_saved;
    if (own && !rest.empty() && wxDirExists(new_path)) {
      dirname = new_path + dirname.Mid(path.length());
      path = new_path;
      nAdjustChartDirs++;
    }
  }
  // Two saved directories can be the same one after this.
  for (size_t i = 0; i < dirs.GetCount(); i++) {
    if (dirs[i].fullpath == path) {
      nAdjustChartDirs++;
      return false;
    }
  }
  return true;
}
