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
 * iOS: a tap on a cell of a grid, and a swipe to the left over a row that
 * shows a round red delete button at the end of the row. wxGrid sends its
 * cell click when the finger goes down, so that a drag over the grid counts
 * as a click too.
 */

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <memory>
#include <utility>

#include <wx/grid.h>

#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPointer>
#include <QWidget>

#include "ios_gui_hooks.h"

namespace {

/** A touch that moves further than this is a drag, not a tap. */
constexpr int kTapSlop = 10;

/** A touch that moves at least this far to the left is a swipe. */
constexpr int kSwipeLength = 60;

/** The largest diameter of the delete button. */
constexpr int kButtonSize = 44;

/** The room between the delete button and the edges of its row. */
constexpr int kButtonMargin = 6;

/** A red disc with a white waste basket; calls on_click when tapped. */
class DeleteButton : public QWidget {
public:
  DeleteButton(QWidget* parent, std::function<void()> on_click)
      : QWidget(parent), m_on_click(std::move(on_click)) {}

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0xff, 0x3b, 0x30));
    painter.drawEllipse(rect());
    // The waste basket, on a grid of 24 units.
    const double u = width() / 24.0;
    auto at = [u](double x, double y) { return QPointF(x * u, y * u); };
    painter.setBrush(Qt::NoBrush);
    painter.setPen(
        QPen(Qt::white, 1.4 * u, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(at(7, 8.5), at(17, 8.5));
    const QPointF handle[] = {at(10, 8.5), at(10, 6.5), at(14, 6.5),
                              at(14, 8.5)};
    painter.drawPolyline(handle, 4);
    const QPointF body[] = {at(8.2, 8.5), at(8.9, 18), at(15.1, 18),
                            at(15.8, 8.5)};
    painter.drawPolyline(body, 4);
    painter.drawLine(at(10.7, 11), at(10.9, 15.5));
    painter.drawLine(at(13.3, 11), at(13.1, 15.5));
  }

  void mousePressEvent(QMouseEvent* ev) override { ev->accept(); }

  void mouseReleaseEvent(QMouseEvent* ev) override {
    ev->accept();
    if (rect().contains(ev->pos())) m_on_click();
  }

private:
  std::function<void()> m_on_click;
};

/** What the handlers of one grid share. */
struct TapState {
  wxPoint down = wxDefaultPosition;
  QPointer<DeleteButton> button;
  /** The row of the delete button, and the number of rows at that time. */
  int row = wxNOT_FOUND;
  int rows = 0;
};

}  // namespace

void ocpnios_BindCellTap(wxGrid* grid, std::function<void(int, int)> on_tap,
                         std::function<void(int)> on_delete) {
  wxWindow* win = grid->GetGridWindow();
  auto state = std::make_shared<TapState>();
  auto on_down = [state](wxMouseEvent& ev) {
    if (state->button && state->button->isVisible()) {
      // A touch next to the delete button only takes it away.
      state->button->hide();
      state->down = wxDefaultPosition;
      return;
    }
    state->down = ev.GetPosition();
  };
  // The second of two quick taps arrives as a double click.
  win->Bind(wxEVT_LEFT_DOWN, on_down);
  win->Bind(wxEVT_LEFT_DCLICK, on_down);
  // The delete button does not move along when the size changes.
  win->Bind(wxEVT_SIZE, [state](wxSizeEvent& ev) {
    if (state->button) state->button->hide();
    ev.Skip();
  });
  // Not to the grid: it would select cells and capture the mouse.
  win->Bind(wxEVT_MOTION, [](wxMouseEvent& ev) {
    if (!ev.Dragging()) ev.Skip();
  });
  win->Bind(wxEVT_LEFT_UP, [grid, win, state, on_tap,
                            on_delete](wxMouseEvent& ev) {
    const wxPoint start = state->down;
    state->down = wxDefaultPosition;
    if (start == wxDefaultPosition) return;
    const wxPoint moved = ev.GetPosition() - start;
    const bool tap =
        std::abs(moved.x) <= kTapSlop && std::abs(moved.y) <= kTapSlop;
    const bool swipe = on_delete && moved.x <= -kSwipeLength &&
                       2 * std::abs(moved.y) < -moved.x;
    if (!tap && !swipe) return;
    const wxPoint pos = grid->CalcUnscrolledPosition(start);
    const int row = grid->YToRow(pos.y);
    const int col = grid->XToCol(pos.x);
    if (row == wxNOT_FOUND || col == wxNOT_FOUND) return;
    if (tap) {
      on_tap(row, col);
      return;
    }
    // The delete button at the right end of the row.
    if (!state->button) {
      state->button =
          new DeleteButton(win->GetHandle(), [grid, state, on_delete] {
            state->button->hide();
            // Not when the list has changed since the swipe.
            if (grid->GetNumberRows() != state->rows) return;
            // Later: on_delete() may ask a question and remove the row.
            const int row = state->row;
            grid->CallAfter([row, on_delete] { on_delete(row); });
          });
    }
    state->row = row;
    state->rows = grid->GetNumberRows();
    const wxRect cell = grid->CellToRect(row, 0);
    const int top = grid->CalcScrolledPosition(cell.GetTopLeft()).y;
    const int size = std::min(kButtonSize, cell.height - 2 * kButtonMargin);
    state->button->setGeometry(win->GetClientSize().x - size - kButtonMargin,
                               top + (cell.height - size) / 2, size, size);
    state->button->show();
    state->button->raise();
  });
}
