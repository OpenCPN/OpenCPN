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
 * iOS: pinch on the chart.
 *
 * An event filter on the Qt application follows the touches and sends a pinch
 * on the chart as wxZoomGestureEvents (start, updates, end) to the OpenGL
 * chart window, with the zoom factor relative to the start and the position
 * between the fingers. Only the first two fingers count. The Qt gesture events
 * on the chart are dropped, except a tap and hold.
 */

#include "gl_headers.h"  // Must come before anything using GL stuff

#include <algorithm>

#include <QApplication>
#include <QEvent>
#include <QGestureEvent>
#include <QLineF>
#include <QTouchEvent>
#include <QWidget>

#include <wx/event.h>
#include <wx/weakref.h>
#include <wx/window.h>

#include "chcanv.h"
#include "gl_chart_canvas.h"

namespace {

// Distances in logical pixels.
constexpr double kMinPinchDist = 20.0;  // fingers closer: no pinch yet
constexpr double kMinFactor = 0.05;
constexpr double kMaxFactor = 20.0;

// The chart canvas that widget is in, if any.
ChartCanvas* CanvasOf(QWidget* widget) {
  for (QWidget* w = widget; w; w = w->parentWidget()) {
    wxWindow* win = wxWindow::QtRetrieveWindowPointer(w);
    if (!win) continue;
    for (; win && !win->IsTopLevel(); win = win->GetParent())
      if (auto* canvas = dynamic_cast<ChartCanvas*>(win)) return canvas;
    return nullptr;
  }
  return nullptr;
}

// The chart canvas under global, if any.
ChartCanvas* CanvasAt(const QPointF& global) {
  return CanvasOf(QApplication::widgetAt(global.toPoint()));
}

// The position of global in the logical pixels of win.
wxPoint LocalPos(wxWindow* win, const QPointF& global) {
  const QPoint p = win->GetHandle()->mapFromGlobal(global.toPoint());
  return wxPoint(p.x(), p.y());
}

// The touch points that are down, without the ones released in this event.
QList<QEventPoint> ActivePoints(const QTouchEvent* touch) {
  QList<QEventPoint> active;
  for (const QEventPoint& p : touch->points())
    if (p.state() != QEventPoint::State::Released) active.append(p);
  return active;
}

class TouchGestures : public QObject {
public:
  using QObject::QObject;

protected:
  bool eventFilter(QObject* obj, QEvent* ev) override {
    switch (ev->type()) {
      case QEvent::TouchBegin:
      case QEvent::TouchUpdate:
        // Followed on the QWindow: the updates of a touch reach only the
        // window, not the widget under the fingers.
        if (obj->isWindowType() && !obj->isWidgetType()) {
          auto* touch = static_cast<QTouchEvent*>(ev);
          const QList<QEventPoint> points = ActivePoints(touch);
          if (points.isEmpty()) break;
          Pinch(points);
        }
        break;
      case QEvent::TouchEnd:
      case QEvent::TouchCancel:
      case QEvent::MouseButtonRelease:
        if (m_pinching) EndPinch();
        break;
      case QEvent::Gesture:
      case QEvent::GestureOverride:
        // A tap and hold passes: wxQt makes the long press from it.
        if (obj->isWidgetType() && CanvasOf(static_cast<QWidget*>(obj))) {
          auto* gesture = static_cast<QGestureEvent*>(ev);
          if (gesture->gesture(Qt::PinchGesture) ||
              !gesture->gesture(Qt::TapAndHoldGesture))
            return true;
        }
        break;
      default:
        break;
    }
    return QObject::eventFilter(obj, ev);
  }

private:
  void Pinch(const QList<QEventPoint>& points) {
    if (points.size() < 2) {
      if (m_pinching) EndPinch();
      return;
    }
    const QPointF a = points[0].globalPosition();
    const QPointF b = points[1].globalPosition();
    const double dist = QLineF(a, b).length();
    const QPointF center = (a + b) / 2.0;
    if (!m_pinching) {
      if (dist < kMinPinchDist) return;
      // Only the OpenGL chart window handles wxEVT_GESTURE_ZOOM.
      ChartCanvas* canvas = CanvasAt(center);
      if (!canvas || !canvas->GetglCanvas()) return;
      m_pinchCanvas = canvas;
      m_pinching = true;
      m_startDist = dist;
      SendZoom(center, 1.0, true, false);
    } else {
      SendZoom(center, std::clamp(dist / m_startDist, kMinFactor, kMaxFactor),
               false, false);
    }
  }

  void EndPinch() {
    m_pinching = false;
    SendZoom(m_lastCenter, m_lastFactor, false, true);
    m_pinchCanvas = nullptr;
  }

  void SendZoom(const QPointF& global, double factor, bool start, bool end) {
    m_lastCenter = global;
    m_lastFactor = factor;
    ChartCanvas* canvas = m_pinchCanvas;
    wxWindow* win = canvas ? canvas->GetglCanvas() : nullptr;
    if (!win || !win->GetHandle()) return;
    // The handler takes the position in the physical pixels of the canvas.
    const wxPoint local = LocalPos(win, global);
    const double scale = canvas->GetDisplayScale();
    wxZoomGestureEvent evt(win->GetId());
    evt.SetEventObject(win);
    evt.SetPosition(
        wxPoint(wxRound(local.x * scale), wxRound(local.y * scale)));
    evt.SetZoomFactor(factor);
    if (start) evt.SetGestureStart();
    if (end) evt.SetGestureEnd();
    win->GetEventHandler()->ProcessEvent(evt);
  }

  bool m_pinching = false;
  wxWeakRef<ChartCanvas> m_pinchCanvas;
  double m_startDist = 1.0;
  QPointF m_lastCenter;
  double m_lastFactor = 1.0;
};

void InstallTouchGestures() {
  if (QCoreApplication* app = QCoreApplication::instance())
    app->installEventFilter(new TouchGestures(app));
}

}  // namespace

Q_COREAPP_STARTUP_FUNCTION(InstallTouchGestures)
