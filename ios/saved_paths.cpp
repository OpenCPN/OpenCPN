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

#include <wx/filefn.h>
#include <wx/string.h>
#include <wx/utils.h>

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

void ocpnios_MapContainerChartDir(wxString& dirname, int& nAdjustChartDirs) {
  const wxString path = dirname.BeforeFirst('^');
  if (wxDirExists(path)) return;
  // .../Containers/Data/Application/<UUID>/<rest> onto this container, which
  // is the home directory of the app.
  const wxString marker("/Containers/Data/Application/");
  const int at = path.Find(marker);
  if (at == wxNOT_FOUND) return;
  const wxString rest = path.Mid(at + marker.length()).AfterFirst('/');
  const wxString new_path = wxGetHomeDir() + "/" + rest;
  if (rest.empty() || !wxDirExists(new_path)) return;
  dirname = new_path + dirname.Mid(path.length());
  nAdjustChartDirs++;
}
