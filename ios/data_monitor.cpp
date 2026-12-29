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
 * iOS: drawing of a data monitor entry on a phone screen.
 */

#include <algorithm>
#include <iterator>

#include <wx/control.h>
#include <wx/dc.h>
#include <wx/string.h>
#include <wx/window.h>

#include "ios_gui_hooks.h"

void IosDrawTtyMessage(wxWindow* win, wxDC& dc, const wxString& ws, int y,
                       int line_height) {
  // The message starts a little indented on the line below the source. What
  // does not fit goes on the third line, shortened with an ellipsis.
  const int x = 2 * win->GetCharWidth();
  const int room = std::max(50, win->GetClientSize().x - x - 4);
  const int row = line_height / 3;
  // The widths of all the beginnings of ws, in one call: the first line takes
  // the longest beginning that fits, at least one character.
  wxArrayInt widths;
  size_t n = ws.length();
  if (dc.GetPartialTextExtents(ws, widths)) {
    auto end = std::upper_bound(widths.begin(), widths.end(), room);
    n = std::max<size_t>(1, std::distance(widths.begin(), end));
  }
  n = std::min(n, ws.length());
  // The widths above are added up per character, so check the real width.
  while (n > 1 && dc.GetTextExtent(ws.Left(n)).GetWidth() > room) n--;
  dc.DrawText(ws.Left(n), x, y + row);
  if (n < ws.length()) {
    wxString rest = ws.Mid(n);
    if (dc.GetTextExtent(rest).GetWidth() > room)
      rest = wxControl::Ellipsize(rest, dc, wxELLIPSIZE_END, room);
    dc.DrawText(rest, x, y + 2 * row);
  }
}
