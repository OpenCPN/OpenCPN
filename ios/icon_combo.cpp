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
 * iOS: OCPNIconCombo (gui/mark_info.h). wxOwnerDrawnComboBox does not work in
 * wxQt, so on iOS the class is a wxChoice (a QComboBox) with an icon per item.
 */

#include <algorithm>

#include <wx/wx.h>
#include <wx/choice.h>

#include <QComboBox>
#include <QIcon>

#include "mark_info.h"

OCPNIconCombo::OCPNIconCombo(wxWindow* parent, wxWindowID id,
                             const wxString& value, const wxPoint& pos,
                             const wxSize& size, int n,
                             const wxString choices[], long style,
                             const wxValidator& validator, const wxString& name)
    : wxChoice(parent, id, pos, size, n, choices, 0, validator, name) {}

int OCPNIconCombo::Append(const wxString& item, wxBitmap bmp) {
  const int index = wxChoice::Append(item);
  QComboBox* combo = GetQComboBox();
  if (combo && bmp.IsOk() && bmp.GetHandle()) {
    combo->setItemIcon(index, QIcon(*bmp.GetHandle()));
    const int side = std::max(combo->iconSize().height(), bmp.GetHeight());
    combo->setIconSize(QSize(side, side));
  }
  return index;
}

void OCPNIconCombo::Clear() { wxChoice::Clear(); }
