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
 * iOS: a list and the row under it as one card with round corners.
 */

#include <wx/window.h>

#include <QEvent>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QWidget>

#include "ios_gui_hooks.h"

namespace {

const int kRadius = 10;

/**
 * Paints over the corners of its parent in the colour around the card:
 * the bottom corners when bottom is set, the top corners unless the
 * widget above is visible.
 */
class CornerOverlay : public QWidget {
public:
  CornerOverlay(QWidget* parent, QWidget* above, bool bottom)
      : QWidget(parent), m_above(above), m_bottom(bottom) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setGeometry(parent->rect());
    parent->installEventFilter(this);
    if (above) above->installEventFilter(this);
    show();
    raise();
  }

protected:
  bool eventFilter(QObject* obj, QEvent* ev) override {
    if (obj == parentWidget() && ev->type() == QEvent::Resize) {
      setGeometry(parentWidget()->rect());
      raise();
    } else if (obj == m_above &&
               (ev->type() == QEvent::Show || ev->type() == QEvent::Hide)) {
      update();
    }
    return QWidget::eventFilter(obj, ev);
  }

  void paintEvent(QPaintEvent*) override {
    QWidget* around = parentWidget()->parentWidget();
    if (!around) return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(around->palette().color(QPalette::Window));
    const int r = kRadius;
    const int w = width();
    const int h = height();
    auto corner = [&](int x, int y, int cx, int cy) {
      QPainterPath square;
      square.addRect(x, y, r, r);
      QPainterPath circle;
      circle.addEllipse(QPointF(cx, cy), r, r);
      painter.drawPath(square.subtracted(circle));
    };
    if (!m_above || m_above->isHidden()) {
      corner(0, 0, r, r);
      corner(w - r, 0, w - r, r);
    }
    if (m_bottom) {
      corner(0, h - r, r, h - r);
      corner(w - r, h - r, w - r, h - r);
    }
  }

private:
  QPointer<QWidget> m_above;
  bool m_bottom;
};

}  // namespace

void ocpnios_CardLook(wxWindow* list, wxWindow* last_row) {
  if (auto* frame = qobject_cast<QFrame*>(list->GetHandle()))
    frame->setFrameStyle(QFrame::NoFrame);
  new CornerOverlay(list->GetHandle(), nullptr, false);
  new CornerOverlay(last_row->GetHandle(), list->GetHandle(), true);
}
