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
 * iOS: the enable column of the connection list (gui/connections_dlg.cpp)
 * drawn as a switch instead of a checkbox.
 */

#include <algorithm>
#include <memory>

#include <wx/dc.h>
#include <wx/graphics.h>
#include <wx/grid.h>

#include "ios_gui_hooks.h"

namespace {

const int kWidth = 51;
const int kHeight = 31;
const int kKnobMargin = 2;

class SwitchCellRenderer : public wxGridCellRenderer {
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

    std::unique_ptr<wxGraphicsContext> gc(
        wxGraphicsContext::CreateFromUnknownDC(dc));
    if (!gc) return;

    // Smaller in a cell that is too small for it.
    const double scale = std::min(
        {1.0, rect.width / double(kWidth), rect.height / double(kHeight)});
    const double width = kWidth * scale;
    const double height = kHeight * scale;
    const double margin = kKnobMargin * scale;
    const double x = rect.x + (rect.width - width) / 2.0;
    const double y = rect.y + (rect.height - height) / 2.0;
    const double knob = height - 2 * margin;
    const bool on = grid.GetCellValue(row, col) == "1";

    gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->SetBrush(wxBrush(on ? wxColour(52, 199, 89) : wxColour(233, 233, 234)));
    gc->DrawRoundedRectangle(x, y, width, height, height / 2.0);
    gc->SetBrush(*wxWHITE_BRUSH);
    gc->DrawEllipse(on ? x + width - margin - knob : x + margin, y + margin,
                    knob, knob);
  }

  wxSize GetBestSize(wxGrid&, wxGridCellAttr&, wxDC&, int, int) override {
    return wxSize(kWidth + 12, kHeight + 10);
  }

  SwitchCellRenderer* Clone() const override {
    return new SwitchCellRenderer();
  }
};

}  // namespace

wxGridCellRenderer* ocpnios_NewSwitchCellRenderer() {
  return new SwitchCellRenderer();
}
