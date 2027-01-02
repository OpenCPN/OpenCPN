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
 * iOS: top level windows as sheets.
 *
 * On iOS every wx top level window (wxDialog, wxFrame) is a Qt top level
 * window on the same screen. OpenCPN gives dialogs their desktop size, which
 * can be wider than a phone, and places them partly off the screen; a window
 * that is not modal can also end up behind the main window.
 *
 * An event filter on the Qt application looks at each top level window when
 * it is first shown (sheet_header.cpp decides its kind and adds the header
 * bar). A sheet fills the usable part of a phone screen, below the status bar
 * and above the home indicator, and is at most 720 pt wide in the middle of
 * an iPad. It stays fitted after it resizes or moves itself and after the
 * screen turns, and its content scrolls when it is higher than the sheet.
 * Sheets and other windows with a title stay above the chart. Menus,
 * tooltips and other popups are left alone.
 *
 * A sheet opened after a tap on the chart or the toolbar closes the other
 * sheets, and a window under a modal dialog takes no taps (modal_guard.cpp).
 */

#include <algorithm>
#include <vector>

#include <QApplication>
#include <QChildEvent>
#include <QElapsedTimer>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QMainWindow>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScroller>
#include <QSizeGrip>
#include <QTimer>
#include <QWidget>
#include <QWindow>

#include <wx/app.h>
#include <wx/log.h>
#include <wx/sizer.h>
#include <wx/window.h>

#include "ais_target_alert_dlg.h"
#include "go_to_position_dlg.h"
#include "sheet_window.h"
#include "ui_look.h"

namespace {

constexpr char kShownSeq[] = "ios_shown_seq";
constexpr char kFitQueued[] = "ios_fit_queued";
constexpr char kSheetScroll[] = "ios_sheet_scroll";
constexpr char kSheetContent[] = "ios_sheet_content";

qint64 g_show_seq = 0;
QPointer<QWidget> g_tap_window;  // the window of the last press
QElapsedTimer g_tap_time;        // since the last release
qint64 g_tap_seq = 0;            // g_show_seq at the last press

int Kind(QWidget* w) { return w->property(kIosSheetKind).toInt(); }

bool IsSheet(QWidget* w) { return Kind(w) == kIosSheetFull; }

qint64 ShownSeq(QWidget* w) { return w->property(kShownSeq).toLongLong(); }

/** The top level windows the layer looks after: no menus, tooltips etc. */
bool IsManagedWindow(QWidget* w) {
  if (!w || !w->isWindow()) return false;
  switch (w->windowType()) {
    case Qt::Popup:
    case Qt::ToolTip:
    case Qt::SplashScreen:
    case Qt::SubWindow:
    case Qt::Desktop:
      return false;
    default:
      // Tooltips and the route console drawn as frameless windows.
      return !(w->windowFlags() & Qt::FramelessWindowHint);
  }
}

/** An iPad, also in landscape. */
bool LargeScreen(const QRect& avail) {
  return std::min(avail.width(), avail.height()) >= 700;
}

/** Width of a sheet: the full width of a phone, at most 720 pt on an iPad. */
int SheetWidth(const QRect& avail) {
  if (!LargeScreen(avail)) return avail.width();
  return std::min(avail.width() - 40, 720);
}

/** Room above a sheet on an iPad, where the chart shows. */
int SheetTopGap(const QRect& avail) { return LargeScreen(avail) ? 24 : 0; }

/** Size and place of a window within the usable part of the screen. */
void FitToScreen(QWidget* w) {
  const QRect avail = IosUsableArea(w);
  if (!avail.isValid()) return;
  QRect g = w->geometry();
  const bool sheet = IsSheet(w);
  wxWindow* ww = wxWindow::QtRetrieveWindowPointer(w);
  if (sheet) {
    // wx and Qt give the window a maximum size equal to the screen when it
    // opens; after turning the screen it would keep the old width.
    if (w->maximumWidth() < avail.width() ||
        w->maximumHeight() < avail.height()) {
      w->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
      if (ww) ww->SetMaxSize(wxDefaultSize);
    }
    g.setWidth(SheetWidth(avail));
    g.setHeight(avail.height() - SheetTopGap(avail));
    // wx's Fit() sets the desktop size as the minimum; what does not fit
    // scrolls (UpdateSheetScroll).
    if (w->minimumWidth() > g.width() || w->minimumHeight() > g.height()) {
      const int min_w = std::min(w->minimumWidth(), g.width());
      const int min_h = std::min(w->minimumHeight(), g.height());
      w->setMinimumSize(min_w, min_h);
      if (ww) ww->SetMinSize(wxSize(min_w, min_h));
    }
  }
  const int width = std::min(g.width(), avail.width());
  const int height = std::min(g.height(), avail.height());
  int x = std::clamp(g.x(), avail.left(), avail.left() + avail.width() - width);
  int y = std::clamp(g.y(), avail.top(), avail.top() + avail.height() - height);
  if (sheet) {
    // In the middle, standing on the bottom edge.
    x = avail.left() + (avail.width() - width) / 2;
    y = avail.top() + avail.height() - height;
  }
  const QRect fitted(x, y, width, height);
  if (fitted != w->geometry()) w->setGeometry(fitted);
}

/**
 * Moves a child that wx adds to a sheet after it got its scroll area into
 * the content of that area, as the children it had already.
 */
class MoveNewChildren : public QObject {
public:
  MoveNewChildren(QWidget* dialog, QScrollArea* area)
      : QObject(dialog), m_dialog(dialog), m_area(area) {}

  bool eventFilter(QObject*, QEvent* ev) override {
    if (ev->type() != QEvent::ChildAdded) return false;
    QPointer<QWidget> child =
        qobject_cast<QWidget*>(static_cast<QChildEvent*>(ev)->child());
    if (!child) return false;
    // After the child is made: wx sets it up after adding it.
    QTimer::singleShot(0, this, [this, child]() {
      if (!child || !m_dialog || !m_area || !m_area->widget()) return;
      if (child->parentWidget() != m_dialog || child == m_area ||
          child->isWindow() || qobject_cast<QSizeGrip*>(child) ||
          child->objectName() == QLatin1String(kIosSheetHeader))
        return;
      const QRect cg = child->geometry();
      const bool visible = child->isVisibleTo(m_dialog);
      child->setParent(m_area->widget());
      child->setGeometry(cg);
      if (visible) child->show();
    });
    return false;
  }

private:
  QPointer<QWidget> m_dialog;
  QPointer<QScrollArea> m_area;
};

/**
 * A sheet higher than its content can be: the wx children go into a Qt
 * scroll area below the header bar. wx does not notice: the scroll area
 * starts at (0, 0) of the window, so places inside the content stay the same.
 */
void UpdateSheetScroll(QWidget* dialog) {
  if (qobject_cast<QMainWindow*>(dialog) || !IsSheet(dialog)) return;
  wxWindow* ww = wxWindow::QtRetrieveWindowPointer(dialog);
  if (!ww || !ww->GetSizer()) return;
  const int need_h = ww->GetSizer()->GetMinSize().y;
  auto* sa =
      dialog->findChild<QScrollArea*>(kSheetScroll, Qt::FindDirectChildrenOnly);
  QWidget* header =
      dialog->findChild<QWidget*>(kIosSheetHeader, Qt::FindDirectChildrenOnly);
  if (!sa) {
    if (need_h <= dialog->height() + 2) return;  // fits
    sa = new QScrollArea(dialog);
    sa->setObjectName(kSheetScroll);
    sa->setFrameShape(QFrame::NoFrame);
    sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sa->setWidgetResizable(false);
    // Only this scroll area, not the scrolling pages inside the sheet.
    sa->setStyleSheet(QString("QScrollArea#%1 { background: transparent; }")
                          .arg(QLatin1String(kSheetScroll)));
    sa->viewport()->setAutoFillBackground(false);
    // Scrolls with a finger, as the rest of the app does.
    QScroller::grabGesture(sa->viewport(), QScroller::LeftMouseButtonGesture);
    auto* content = new QWidget;
    content->setObjectName(kSheetContent);
    sa->setWidget(content);
    // A copy of the list: setParent() takes the child out of it.
    const QObjectList kids = dialog->children();
    for (QObject* o : kids) {
      auto* c = qobject_cast<QWidget*>(o);
      if (!c || c == sa || c == header || c->isWindow() ||
          qobject_cast<QSizeGrip*>(c))
        continue;
      const QRect cg = c->geometry();
      const bool visible = c->isVisibleTo(dialog);
      c->setParent(content);
      c->setGeometry(cg);
      if (visible) c->show();
    }
    sa->show();
    dialog->installEventFilter(new MoveNewChildren(dialog, sa));
  }
  QWidget* content = sa->widget();
  sa->setGeometry(0, 0, dialog->width(), dialog->height());
  const int content_h = std::max(dialog->height(), need_h);
  content->resize(dialog->width(), content_h);
  // wx lays out on the window height and squeezes blocks together: lay out
  // on the full content height, also for wx itself, and once more after wx's
  // own layout for this change of size.
  ww->SetVirtualSize(-1, content_h);
  ww->GetSizer()->SetDimension(0, 0, dialog->width(), content_h);
  QPointer<QWidget> guard(dialog);
  QTimer::singleShot(0, dialog, [guard, ww, content_h]() {
    if (!guard || !ww->GetSizer()) return;
    ww->GetSizer()->SetDimension(0, 0, guard->width(), content_h);
  });
  if (header) header->raise();
}

/**
 * A window above the chart: a dialog, or a frame with a title (Data
 * Monitor, AIS target query). Not the main window, not helper windows
 * without a title.
 */
bool IsFloatingWindow(QWidget* w) {
  if (!IsManagedWindow(w) || !w->isVisible()) return false;
  const Qt::WindowType type = w->windowType();
  if (type == Qt::Dialog) return true;
  if (type != Qt::Window && type != Qt::Tool) return false;
  return !IosIsMainWindow(w) && !w->windowTitle().isEmpty();
}

/**
 * Qt on iOS stacks top level windows by level: a plain window (Qt::Window,
 * also a dialog that is not modal) shares the level of the main window and
 * can end up behind it, also after raise(). Qt::Tool is above it. The
 * platform window (QWindow) of such a window gets the type Qt::Tool; the
 * widget itself stays as it is, so wx notices nothing. Modal windows are
 * above both already.
 */
void RaiseWindowLevel(QWidget* w) {
  const Qt::WindowType type = w->windowType();
  if (type == Qt::Dialog) {
    if (w->isModal()) return;
  } else if (type != Qt::Window || IosIsMainWindow(w) ||
             w->windowTitle().isEmpty()) {
    return;
  }
  QWindow* qw = w->windowHandle();
  if (!qw || qw->type() == Qt::Tool) return;
  qw->setFlags((qw->flags() & ~Qt::WindowType_Mask) | Qt::Tool);
}

/**
 * A window opened in landscape got a minimum width from wx; after turning to
 * portrait Qt could not make it narrower. The minimum goes down to the
 * usable area and wx lays it out again.
 */
void ShrinkToArea(QWidget* top) {
  const QRect avail = IosUsableArea(top);
  if (!avail.isValid()) return;
  if (top->minimumWidth() <= avail.width() &&
      top->minimumHeight() <= avail.height() && top->width() <= avail.width())
    return;
  wxWindow* ww = wxWindow::QtRetrieveWindowPointer(top);
  const int min_w = std::min(top->minimumWidth(), avail.width());
  const int min_h = std::min(top->minimumHeight(), avail.height());
  if (ww) ww->SetMinSize(wxSize(min_w, min_h));
  top->setMinimumSize(min_w, min_h);
  if (top->width() > avail.width()) top->resize(avail.width(), top->height());
  if (ww) {
    if (ww->GetSizer()) ww->GetSizer()->Layout();
    ww->Layout();
  }
}

/**
 * Brings the windows above the chart to the front, floating panes first and
 * then the others in the order they were shown. With refit (after the screen
 * turned), each first goes back to the size it asked for and is fitted again.
 */
void RaiseFloatingWindows(bool refit) {
  std::vector<QWidget*> order;
  std::vector<QWidget*> rest;
  for (QWidget* top : QApplication::topLevelWidgets()) {
    if (!IsFloatingWindow(top)) continue;
    if (Kind(top) == kIosSheetFloating)
      order.push_back(top);
    else
      rest.push_back(top);
  }
  std::stable_sort(rest.begin(), rest.end(), [](QWidget* a, QWidget* b) {
    return ShownSeq(a) < ShownSeq(b);
  });
  order.insert(order.end(), rest.begin(), rest.end());
  QWidget* last = nullptr;
  for (QWidget* top : order) {
    if (refit) {
      // Back to the size asked for first: a window shortened in landscape
      // would stay too small after turning back.
      const QSize wanted = top->property(kIosWantedSize).toSize();
      if (wanted.isValid()) top->resize(wanted);
      ShrinkToArea(top);
      FitToScreen(top);
      UpdateSheetScroll(top);
    }
    top->raise();
    last = top;
  }
  if (refit && last) last->activateWindow();
}

/** True when b is a or one of its wx parents. */
bool WxRelated(wxWindow* a, wxWindow* b) {
  for (wxWindow* p = a; p; p = p->GetParent())
    if (p == b) return true;
  return false;
}

/**
 * An alert: no other sheet closes it (closing the AIS alert acknowledges it),
 * and it closes no other.
 */
bool IsAlert(wxWindow* w) { return dynamic_cast<OCPN_AlertDialog*>(w); }

/**
 * Closes a sheet for another one, as its OK would. Go To Position with its
 * Cancel: its OK moves the chart.
 */
void CloseForOther(QWidget* o) {
  if (auto* go_to = dynamic_cast<GoToPositionDialog*>(
          wxWindow::QtRetrieveWindowPointer(o))) {
    wxCommandEvent ev(wxEVT_BUTTON, ID_GOTOPOS_CANCEL);
    ev.SetEventObject(go_to);
    go_to->GetEventHandler()->ProcessEvent(ev);
  } else if (auto* ok = o->findChild<QPushButton*>(kIosSheetOk)) {
    ok->click();  // does nothing when disabled
  } else {
    o->close();
  }
}

/**
 * A sheet opened by a tap just now on the chart or the toolbar closes the
 * other sheets, as their OK would: on an iPad they would stay under it.
 * OK keeps what was changed in them, as it does when tapped. What a sheet
 * opens itself and the windows it belongs to (wx parents) stay, as do a
 * sheet with its own header (Options), a sheet that waits in ShowModal()
 * or is under one, a sheet whose OK is disabled and alerts. Go To Position
 * closes with its Cancel, and closes no other.
 * Only the sheets that were open before that tap: a sheet that is slow to
 * open the first time (Route Manager) can come after the one of a later
 * tap.
 */
void CloseOtherSheets(QWidget* w) {
  if (!w || !w->isVisible() || !IsSheet(w)) return;
  if (!g_tap_time.isValid() || g_tap_time.elapsed() > 1500) return;
  if (!g_tap_window || !IosIsMainWindow(g_tap_window)) return;
  if (ShownSeq(w) <= g_tap_seq) return;  // not opened by the last tap
  wxWindow* ww = wxWindow::QtRetrieveWindowPointer(w);
  if (IsAlert(ww) || dynamic_cast<GoToPositionDialog*>(ww)) return;
  std::vector<QPointer<QWidget>> others;
  for (QWidget* o : QApplication::topLevelWidgets()) {
    if (o == w || !o->isVisible() || !IsSheet(o) || IosIsMainWindow(o) ||
        ShownSeq(o) > g_tap_seq)
      continue;
    if (o->isAncestorOf(w)) continue;  // opened from o
    if (o->property(kIosOwnHeader).toBool() || IosUnderModal(o) ||
        IosIsModal(o))
      continue;
    wxWindow* ow = wxWindow::QtRetrieveWindowPointer(o);
    if (IsAlert(ow)) continue;
    if (ww && ow && (WxRelated(ww, ow) || WxRelated(ow, ww))) continue;
    others.emplace_back(o);
  }
  // Guarded: closing one can close or delete others, or the new one.
  QPointer<QWidget> guard(w);
  for (const QPointer<QWidget>& o : others) {
    if (!guard) return;
    if (!o || !o->isVisible()) continue;
    wxLogMessage("iOS: sheet '%s' closes for '%s'",
                 wxString::FromUTF8(o->windowTitle().toUtf8().constData()),
                 wxString::FromUTF8(guard->windowTitle().toUtf8().constData()));
    CloseForOther(o);
  }
}

/** Fits a sheet again once the current events are handled, once. */
void QueueFit(QWidget* w) {
  if (w->property(kFitQueued).toBool()) return;
  w->setProperty(kFitQueued, true);
  QPointer<QWidget> guard(w);
  QTimer::singleShot(0, w, [guard]() {
    if (!guard) return;
    guard->setProperty(kFitQueued, false);
    if (!guard->isVisible()) return;
    FitToScreen(guard);
    UpdateSheetScroll(guard);
  });
}

class SheetWindowFilter : public QObject {
public:
  using QObject::QObject;

protected:
  bool eventFilter(QObject* obj, QEvent* ev) override {
    if (!obj->isWidgetType()) return false;
    auto* w = static_cast<QWidget*>(obj);
    if (DropUnderModal(w, ev)) return true;
    if (ev->type() == QEvent::MouseButtonPress) {
      g_tap_window = w->window();
      g_tap_seq = g_show_seq;
    }
    if (ev->type() == QEvent::MouseButtonRelease) g_tap_time.start();
    if (!w->isWindow()) return false;
    switch (ev->type()) {
      case QEvent::Show:
        OnShow(w);
        break;
      case QEvent::Move:
        // A window that places itself after it is shown (the Data Monitor
        // centres itself).
        if (IsSheet(w) && w->isVisible()) QueueFit(w);
        break;
      case QEvent::Resize:
        OnResize(w);
        break;
      case QEvent::WindowActivate:
        // The main window in front (a tap on the chart): the windows above
        // the chart in front again.
        if (!IsFloatingWindow(w))
          QTimer::singleShot(0, this, []() { RaiseFloatingWindows(false); });
        break;
      case QEvent::StyleChange:
        // The main window gets a new style sheet for a new look (ui_look.mm).
        if (IosIsMainWindow(w)) IosRestyleSheetHeaders();
        break;
      default:
        break;
    }
    return false;
  }

private:
  /** True for a window under a modal dialog; floating windows are not. */
  static bool UnderModal(QWidget* w) {
    QWidget* top = w->window();
    return Kind(top) != kIosSheetFloating && IosUnderModal(top);
  }

  /**
   * Touches on a window under a modal dialog go nowhere, from the press on:
   * the release of the tap that opened the modal dialog still reaches its
   * button. Floating windows stay usable.
   */
  bool DropUnderModal(QWidget* w, QEvent* ev) {
    switch (ev->type()) {
      case QEvent::MouseButtonPress:
      case QEvent::MouseButtonDblClick:
        m_mouse_under_modal = UnderModal(w);
        return m_mouse_under_modal;
      case QEvent::TouchBegin:
        m_touch_under_modal = UnderModal(w);
        return m_touch_under_modal;
      case QEvent::MouseMove:
      case QEvent::MouseButtonRelease:
        return m_mouse_under_modal;
      case QEvent::TouchUpdate:
      case QEvent::TouchEnd:
        return m_touch_under_modal;
      default:
        return false;
    }
  }

  void OnShow(QWidget* w) {
    if (!IsManagedWindow(w) || IosIsMainWindow(w)) return;
    w->setProperty(kShownSeq, ++g_show_seq);
    w->setProperty(kIosWantedSize, w->size());
    // No resize grip: windows are not resized by hand on iOS.
    for (QSizeGrip* grip : w->findChildren<QSizeGrip*>()) grip->hide();
    IosEnsureSheetHeader(w);
    FitToScreen(w);
    RaiseWindowLevel(w);
    // Again right after this event round and after 250 ms: a window opened
    // from a tap would otherwise end up behind the main window when the tap
    // is handled.
    QPointer<QWidget> guard(w);
    for (int delay : {0, 250}) {
      QTimer::singleShot(delay, w, [guard]() {
        if (!guard || !guard->isVisible()) return;
        FitToScreen(guard);
        UpdateSheetScroll(guard);
        guard->raise();
        if (Kind(guard) != kIosSheetFloating) guard->activateWindow();
      });
    }
    if (IsSheet(w))
      QTimer::singleShot(0, w, [guard]() { CloseOtherSheets(guard); });
  }

  void OnResize(QWidget* w) {
    if (IosIsMainWindow(w)) {
      // The main window has a new size (the screen turned): fit the open
      // windows again once the size has settled.
      if (!m_refit) {
        m_refit = new QTimer(this);
        m_refit->setSingleShot(true);
        m_refit->setInterval(250);
        QObject::connect(m_refit, &QTimer::timeout, this,
                         []() { RaiseFloatingWindows(true); });
      }
      m_refit->start();
      return;
    }
    if (!IsSheet(w)) return;
    // A sheet that makes itself smaller (Fit() after new content): the full
    // sheet again.
    if (w->isVisible()) QueueFit(w);
    IosPlaceSheetHeader(w);
    if (w->findChild<QScrollArea*>(kSheetScroll, Qt::FindDirectChildrenOnly))
      UpdateSheetScroll(w);
  }

  QTimer* m_refit = nullptr;
  // The current mouse press or touch started under a modal dialog.
  bool m_mouse_under_modal = false;
  bool m_touch_under_modal = false;
};

void InstallSheetWindows() {
  QCoreApplication* app = QCoreApplication::instance();
  if (!app) return;
  auto* filter = new SheetWindowFilter(app);
  app->installEventFilter(filter);
  IosStartModalGuard();
  // The screen turned: fit the open windows again and bring them to the
  // front. Three times, as the main window gets its new size only after a
  // few event rounds.
  if (QScreen* screen = QGuiApplication::primaryScreen()) {
    QObject::connect(screen, &QScreen::geometryChanged, filter, [filter]() {
      for (int delay : {100, 400, 1000})
        QTimer::singleShot(delay, filter, []() { RaiseFloatingWindows(true); });
    });
  }
}

}  // namespace

bool IosIsMainWindow(QWidget* w) {
  // GetTopWindow() is the main frame once OpenCPN has set it with
  // SetTopWindow(); before that it is the first top level window.
  wxWindow* top = wxTheApp ? wxTheApp->GetTopWindow() : nullptr;
  if (top && top->GetHandle()) return top->GetHandle()->window() == w;
  // Without a top window: by size. Not later, as during a turn the main
  // window is briefly smaller than the screen.
  QScreen* screen =
      w->screen() ? w->screen() : QGuiApplication::primaryScreen();
  if (!screen) return false;
  const QRect s = screen->geometry();
  return w->width() >= s.width() - 2 && w->height() >= s.height() * 9 / 10;
}

QRect IosUsableArea(QWidget* w) {
  QScreen* screen =
      w->screen() ? w->screen() : QGuiApplication::primaryScreen();
  QRect avail = screen ? screen->availableGeometry() : QRect();
  // availableGeometry() runs below the status bar and the island on iOS. The
  // main window knows better: from the top of its menu bar (or its central
  // widget) to the bottom of its central widget, within its safe area.
  bool have_main = false;
  for (QWidget* top : QApplication::topLevelWidgets()) {
    auto* mw = qobject_cast<QMainWindow*>(top);
    if (!mw || mw == w || !mw->isVisible() || !mw->centralWidget()) continue;
    if (!IosIsMainWindow(mw)) continue;
    // menuWidget(), not menuBar(): menuBar() makes an empty one.
    QWidget* mb = mw->menuWidget();
    QWidget* first = mb && mb->isVisible() ? mb : mw->centralWidget();
    int top_y = first->mapToGlobal(QPoint(0, 0)).y();
    QWidget* c = mw->centralWidget();
    int bottom_y = c->mapToGlobal(QPoint(0, c->height())).y();
    // A sheet also covers the status line (SOG, COG) below the chart.
    if (Kind(w) == kIosSheetFull)
      bottom_y = mw->mapToGlobal(QPoint(0, mw->height())).y();
    if (QWindow* qw = mw->windowHandle()) {
      const QMargins m = qw->safeAreaMargins();
      // In dusk and night the iOS status bar is hidden (ui_look.mm) and the
      // top margin shrinks; sheets would grow at each change. The margin
      // with the bar, per orientation; on an iPad 24 pt if not seen yet.
      static int bar_top[2] = {-1, -1};
      const int o = mw->width() > mw->height() ? 1 : 0;
      int margin_top = m.top();
      if (IosCurrentUiLook() < kUiDusk)
        bar_top[o] = m.top();
      else if (bar_top[o] >= 0)
        margin_top = std::max(margin_top, bar_top[o]);
      else if (std::min(mw->width(), mw->height()) >= 700)
        margin_top = std::max(margin_top, 24);
      top_y = std::max(top_y, mw->mapToGlobal(QPoint(0, margin_top)).y());
      // Above the home indicator.
      bottom_y = std::min(
          bottom_y, mw->mapToGlobal(QPoint(0, mw->height() - m.bottom())).y());
    }
    if (bottom_y - top_y > 100) {
      const QRect r(avail.left(), top_y, avail.width(), bottom_y - top_y);
      avail = avail.isValid() ? avail.intersected(r) : r;
    }
    // In landscape the island is at the left or right.
    if (QWindow* qw = mw->windowHandle()) {
      const QMargins m = qw->safeAreaMargins();
      if (m.left() > 0 || m.right() > 0)
        avail.adjust(m.left(), 0, -m.right(), 0);
    }
    have_main = true;
    break;
  }
  // Without a main window (windows during startup): keep the status bar and
  // the home indicator free. Only when the window starts at the top: the
  // safe area of a window that is partly off the screen is not reliable.
  if (!have_main && avail.isValid()) {
    if (QWindow* qw = w->windowHandle()) {
      const QMargins m = qw->safeAreaMargins();
      if (w->y() <= avail.top() && avail.top() < m.top())
        avail.adjust(0, m.top(), 0, -m.bottom());
    }
  }
  return avail;
}

// Runs once QApplication exists (wxApp makes it in wxEntry).
Q_COREAPP_STARTUP_FUNCTION(InstallSheetWindows)
