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
 * iOS: plugin panes float over the chart.
 */

#include "gl_headers.h"  // Must come before anything using GL stuff

#include <wx/wx.h>
#include <wx/aui/aui.h>

#include "chcanv.h"
#include "ios_gui_hooks.h"

// Plugin panes (Dashboard, Tactics) are not docked next to the chart, where a
// pane takes a whole column of the screen. A pane docked in a saved layout
// floats at startup.
void ocpnios_FloatPluginPanes(wxAuiManager* mgr) {
  if (!mgr) return;
  bool changed = false;
  wxAuiPaneInfoArray& panes = mgr->GetAllPanes();
  for (size_t i = 0; i < panes.GetCount(); i++) {
    wxAuiPaneInfo& pane = panes.Item(i);
    if (!pane.window || dynamic_cast<ChartCanvas*>(pane.window)) continue;
    if (pane.IsToolbar()) continue;
    pane.Dockable(false);
    if (pane.IsDocked()) {
      pane.Float();
      if (pane.floating_pos.x < 0 || pane.floating_pos.y < 0)
        pane.FloatingPosition(80, 80);
      changed = true;
    }
  }
  if (changed) mgr->Update();
}
