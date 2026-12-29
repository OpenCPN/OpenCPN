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
 * iOS: a button shown as a row of a list, or as a row of its own.
 */

#include <wx/button.h>

#include <QPushButton>

#include "ios_gui_hooks.h"

void ocpnios_RowButtonLook(wxButton* button) {
  wxString label = button->GetLabel();
  if (label.EndsWith("...")) label.RemoveLast(3);
  button->SetLabel("+ " + label);
  if (auto* qt = qobject_cast<QPushButton*>(button->GetHandle()))
    qt->setStyleSheet(
        "QPushButton { background: white; color: black;"
        " border: none; text-align: left;"
        " padding: 10px 4px; }"
        "QPushButton:pressed { background: #e5e5ea; }");
}

void ocpnios_NavRowLook(wxButton* button) {
  if (auto* qt = qobject_cast<QPushButton*>(button->GetHandle()))
    qt->setStyleSheet(
        "QPushButton { background: white; color: black;"
        " border: none; border-radius: 10px; text-align: left;"
        " padding: 10px 4px; }"
        "QPushButton:pressed { background: #e5e5ea; }");
}
