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
 * iOS parts of the main frame: colours of the interface around the chart,
 * the end of the startup sequence and resizing.
 */

#include "gl_headers.h"  // Must come before anything using GL stuff

#include <wx/wx.h>

#include <QGuiApplication>
#include <QTimer>

#include "about.h"
#include "about_frame_impl.h"
#include "chcanv.h"
#include "ios_gui_hooks.h"
#include "model/safe_mode.h"
#include "navutil.h"
#include "ocpn_frame.h"
#include "routemanagerdialog.h"
#include "ui_look.h"
#include "viewport.h"

// Day follows the system's light or dark mode; dusk and night are always
// dark. High contrast changes only the chart.
static OcpnIosUiLook CurrentLook() {
  switch (global_color_scheme) {
    case GLOBAL_COLOR_SCHEME_DUSK:
      return kUiDusk;
    case GLOBAL_COLOR_SCHEME_NIGHT:
    case GLOBAL_COLOR_SCHEME_NIGHT_HICON:
      return kUiNight;
    default:
      return IosSystemDark() ? kUiDark : kUiLight;
  }
}

static void ApplyLook(wxFrame* frame) {
  if (!frame || !frame->GetHandle()) return;
  const OcpnIosUiLook look = CurrentLook();
  static int s_last = -1;
  // A new look sets a new style sheet, which makes Qt lay out every window
  // again, also a hidden Route & Mark Manager, whose mark list can still
  // point at the icon list that ReloadAllIcons() deleted. Attach the current
  // list first.
  const bool changed = look != s_last;
  if (changed && pRouteManagerDialog) pRouteManagerDialog->UpdateWptListCtrl();
  s_last = look;
  IosApplyUiLook(frame->GetHandle(), look);
  // The About dialog is kept and keeps the colours it was created with. As
  // for the AIS target query dialog, rebuild it in the new colours.
  if (changed && g_pAboutDlg) {
    const bool shown = g_pAboutDlg->IsShown();
    g_pAboutDlg->Destroy();
    g_pAboutDlg = nullptr;
    if (shown) {
      g_pAboutDlg = new AboutFrameImpl(frame);
      g_pAboutDlg->Show();
    }
  }
}

// The system can switch between light and dark while the app runs (Control
// Center, or at sunset) without telling the app's windows, which carry a
// style override.
static void WatchSystemLook() {
  static QTimer* timer = nullptr;
  if (timer) return;
  timer = new QTimer(qApp);
  static bool last = IosSystemDark();
  QObject::connect(timer, &QTimer::timeout, qApp, [] {
    const bool now = IosSystemDark();
    if (now == last) return;
    last = now;
    if (gFrame) ApplyLook(gFrame);
  });
  timer->start(1000);
}

void IosApplySchemeColors(wxFrame* frame) {
  ApplyLook(frame);
  WatchSystemLook();
}

void IosOnStartupDone() {
  // iOS does not end an app cleanly: it is suspended and later killed. The
  // safe mode check file then stayed, and every start offered to run in
  // safe mode. The startup has succeeded here.
  safe_mode::MarkStartAsOk();

  // For the same reason OpenCPN never wrote its settings on exit: save them
  // each time the app goes to the background.
  static bool connected = false;
  if (connected || !qGuiApp) return;
  connected = true;
  QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, qGuiApp,
                   [](Qt::ApplicationState state) {
                     if (state != Qt::ApplicationSuspended || !pConfig) return;
                     pConfig->UpdateSettings();
                     pConfig->Flush();
                     wxLogMessage("iOS: settings saved (background)");
                     wxLog::FlushActive();
                   });
}

// Called by MyFrame::OnSize() instead of ODoSetSize().
void MyFrame::IosOnSize() {
  // After a rotation several size events arrive, and each full layout takes a
  // while: the charts are resized once per new size, the rest once at the end.
  static wxSize s_last(-1, -1);
  // ODoSetSize() resizes the frame itself while it builds the status bar.
  if (m_ios_in_set_size) return;
  // First resize only the charts, which is fast, then lay out the status bar,
  // toolbar and panes once. OpenCPN also sends a size event with the same size
  // to ask for a new layout (SendSizeEvent()).
  const wxSize now = GetClientSize();
  if (now != s_last) {
    s_last = now;
    SetCanvasSizes(now);
    for (unsigned int i = 0; i < g_canvasArray.GetCount(); i++)
      if (g_canvasArray.Item(i)) g_canvasArray.Item(i)->Refresh(false);
  }
  static bool s_pending = false;
  if (s_pending) return;
  s_pending = true;
  CallAfter([this]() {
    s_pending = false;
    ODoSetSize();
  });
}
