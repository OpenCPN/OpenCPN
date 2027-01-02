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

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QPalette>
#include <QTimer>
#include <QWidget>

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
  if (look != s_last && pRouteManagerDialog)
    pRouteManagerDialog->UpdateWptListCtrl();
  s_last = look;
  IosApplyUiLook(frame->GetHandle(), look);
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

/**
 * wxQt gives each window the window colour of the palette it is made in as
 * its background; a Route Manager made by day kept its light pages at night,
 * under white text. The windows that still have the old colour get the new.
 */
static void FollowBackground(wxWindow* w, const wxColour& from,
                             const wxColour& to) {
  if (w->UseBgCol() && w->GetBackgroundColour() == from)
    w->wxWindowBase::SetBackgroundColour(to);
  for (wxWindow* c : w->GetChildren())
    if (!c->IsTopLevel()) FollowBackground(c, from, to);
}

/**
 * Below a window with colours of its own, as most of OpenCPN's windows on
 * wxQt, a new palette of the application reached the widgets only at the
 * next change: after night and back to day an open Route Manager kept its
 * dark lists and buttons. Each widget without colours of its own takes the
 * palette of its parent again, from the window down.
 */
static void InheritPalette(QWidget* w) {
  if (!w->testAttribute(Qt::WA_SetPalette)) w->setPalette(QPalette());
  for (QObject* c : w->children()) {
    auto* cw = qobject_cast<QWidget*>(c);
    if (cw && !cw->isWindow()) InheritPalette(cw);
  }
}

namespace {
/** Open and hidden windows follow a new palette of the application. */
class PaletteWatch : public QObject {
public:
  using QObject::QObject;
  bool eventFilter(QObject* obj, QEvent* ev) override {
    if (obj == qApp && ev->type() == QEvent::ApplicationPaletteChange)
      QTimer::singleShot(0, qApp, [this] { Follow(); });
    return false;
  }

private:
  void Follow() {
    const QColor now = QApplication::palette().color(QPalette::Window);
    if (now != m_window) {
      const wxColour from(m_window.red(), m_window.green(), m_window.blue());
      const wxColour to(now.red(), now.green(), now.blue());
      for (wxWindow* tlw : wxTopLevelWindows) FollowBackground(tlw, from, to);
      m_window = now;
    }
    for (QWidget* top : QApplication::topLevelWidgets()) {
      InheritPalette(top);
      top->update();
    }
  }
  QColor m_window = QApplication::palette().color(QPalette::Window);
};
}  // namespace

void IosApplySchemeColors(wxFrame* frame) {
  static PaletteWatch* watch = nullptr;
  if (!watch && qApp) qApp->installEventFilter(watch = new PaletteWatch(qApp));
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
