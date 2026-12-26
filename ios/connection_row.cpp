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
 * iOS: the text of a row of the connection list (gui/src/connections_dlg.cpp):
 * the data port on the first line, the details and the state of the
 * connection in grey on the second.
 */

#include <algorithm>

#include <wx/control.h>
#include <wx/dc.h>
#include <wx/grid.h>
#include <wx/intl.h>

#include "ios_gui_hooks.h"
#include "model/conn_states.h"

namespace {

/** The state column of the list, hidden on iOS. */
const int kStateCol = 4;
const int kLineGap = 2;

/** Draws the first line of the cell, and the rest and the state below it. */
class RowTextRenderer : public wxGridCellStringRenderer {
public:
  void Draw(wxGrid& grid, wxGridCellAttr& attr, wxDC& dc, const wxRect& rect,
            int row, int col, bool) override {
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(attr.GetBackgroundColour()));
    dc.DrawRectangle(rect);
    // The line under the row: the grid draws none.
    dc.SetPen(wxPen(grid.GetGridLineColour()));
    dc.DrawLine(rect.GetLeft(), rect.GetBottom(), rect.GetRight() + 1,
                rect.GetBottom());

    const wxString text = grid.GetCellValue(row, col);
    wxString first = text.BeforeFirst('\n');
    const wxString details = text.AfterFirst('\n');
    const wxString state = grid.GetCellValue(row, kStateCol);

    // The second line in a smaller font, so that the state fits a phone.
    const wxFont font = attr.GetFont();
    const wxFont small_font = font.Scaled(0.85f);
    const int room = std::max(20, rect.width - 4);
    dc.SetFont(small_font);
    wxString second = details;
    if (!state.empty()) {
      // Shorten the details, not the state, so that the state stays whole
      // on a narrow phone. Each try is measured as a whole, with the width
      // of a character to spare.
      const wxString sep = wxString::FromUTF8("  \u00b7  ");
      const int details_room = room - dc.GetTextExtent(state).x -
                               dc.GetTextExtent(sep).x - dc.GetCharWidth();
      wxString shown = details;
      if (dc.GetTextExtent(shown).x > details_room) {
        while (!shown.empty() &&
               dc.GetTextExtent(shown + "...").x > details_room)
          shown.RemoveLast();
        shown.Trim();
        while (shown.EndsWith(wxString::FromUTF8("\u00b7"))) {
          shown.RemoveLast();
          shown.Trim();
        }
        if (!shown.empty()) shown += "...";
      }
      second = shown.empty() ? state : shown + sep + state;
    }
    if (dc.GetTextExtent(second).x > room)
      second = wxControl::Ellipsize(second, dc, wxELLIPSIZE_END, room);
    const int small_line = dc.GetCharHeight();
    dc.SetFont(font);
    first = wxControl::Ellipsize(first, dc, wxELLIPSIZE_END, room);
    const int line = dc.GetCharHeight();
    const int top = rect.y + (rect.height - line - small_line - kLineGap) / 2;
    dc.SetTextForeground(attr.GetTextColour());
    dc.DrawText(first, rect.x + 2, top);
    dc.SetFont(small_font);
    dc.SetTextForeground(wxColour(142, 142, 147));  // secondary label
    dc.DrawText(second, rect.x + 2, top + line + kLineGap);
  }

  RowTextRenderer* Clone() const override { return new RowTextRenderer(); }
};

}  // namespace

wxGridCellRenderer* ocpnios_NewConnectionTextRenderer() {
  return new RowTextRenderer();
}

wxString ocpnios_ConnStateWord(ConnState state) {
  switch (state) {
    case ConnState::NoData:
      return _("No data");
    case ConnState::Unavailable:
      return _("Unreachable");
    case ConnState::Ok:
      return _("Receiving");
    default:
      return wxString();
  }
}
