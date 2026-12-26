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
 * iOS: a tap on a cell of a grid. wxGrid sends its cell click when the
 * finger goes down, so that a drag over the grid counts as a click too.
 */

#include <cstdlib>
#include <memory>

#include <wx/grid.h>

#include "ios_gui_hooks.h"

namespace {

/** A touch that moves further than this is a drag, not a tap. */
constexpr int kTapSlop = 10;

}  // namespace

void ocpnios_BindCellTap(wxGrid* grid, std::function<void(int, int)> on_tap) {
  wxWindow* win = grid->GetGridWindow();
  auto down = std::make_shared<wxPoint>(wxDefaultPosition);
  auto on_down = [down](wxMouseEvent& ev) { *down = ev.GetPosition(); };
  // The second of two quick taps arrives as a double click.
  win->Bind(wxEVT_LEFT_DOWN, on_down);
  win->Bind(wxEVT_LEFT_DCLICK, on_down);
  // Not to the grid: it would select cells and capture the mouse.
  win->Bind(wxEVT_MOTION, [](wxMouseEvent& ev) {
    if (!ev.Dragging()) ev.Skip();
  });
  win->Bind(wxEVT_LEFT_UP, [grid, down, on_tap](wxMouseEvent& ev) {
    const wxPoint start = *down;
    *down = wxDefaultPosition;
    if (start == wxDefaultPosition) return;
    const wxPoint moved = ev.GetPosition() - start;
    if (std::abs(moved.x) > kTapSlop || std::abs(moved.y) > kTapSlop) return;
    const wxPoint pos = grid->CalcUnscrolledPosition(start);
    const int row = grid->YToRow(pos.y);
    const int col = grid->XToCol(pos.x);
    if (row == wxNOT_FOUND || col == wxNOT_FOUND) return;
    on_tap(row, col);
  });
}
