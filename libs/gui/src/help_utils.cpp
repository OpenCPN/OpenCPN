/***************************************************************************
 *   Copyright (C) 2025  Alec Leamas                                       *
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
 **************************************************************************/

#include "libgui/help_utils.h"

#include <wx/frame.h>
#include <wx/sizer.h>
#include <wx/statline.h>
#include <wx/stattext.h>

namespace libgui {

InfoFrame::InfoFrame(wxWindow* parent, const std::string& header,
                     const std::string& info)
    : wxFrame(parent, wxID_ANY, header) {
  auto flags = wxSizerFlags().Expand();
  auto vbox = new wxBoxSizer(wxVERTICAL);
  vbox->Add(new wxStaticText(this, wxID_ANY, info), flags.Border());
  vbox->Add(new wxStaticLine(this, wxID_ANY), flags);
  auto button_sizer = new wxStdDialogButtonSizer();
  auto ok_btn = new wxButton(this, wxID_OK);
  ok_btn->Bind(wxEVT_COMMAND_BUTTON_CLICKED, [&](wxCommandEvent&) { Hide(); });
  button_sizer->SetAffirmativeButton(ok_btn);
  vbox->Add(button_sizer, flags.Border());
  button_sizer->Realize();
  SetSizer(vbox);
  wxWindow::Layout();
  Hide();
}

HelpButton::HelpButton(wxWindow* parent, const std::string& header,
                       const std::string& info)
    : wxButton(parent, wxID_HELP),
      m_info_frame(new InfoFrame(parent, header, info)) {

  Bind(wxEVT_COMMAND_BUTTON_CLICKED, [&](wxCommandEvent&) {
    m_info_frame->Fit();
    m_info_frame->Show();
    m_info_frame->Raise();
  });
}

}  // namespace libgui
