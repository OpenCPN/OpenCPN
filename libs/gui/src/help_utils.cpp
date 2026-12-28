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

#include <sstream>

#include <wx/frame.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/statline.h>
#include <wx/stattext.h>

static bool IsWindows() {
  return wxPlatformInfo::Get().GetOperatingSystemId() & wxOS_WINDOWS;
}

#ifdef __OCPN__IOS__
static bool IsIos() { return true; }
#else
static bool IsIos() { return false; }
#endif

/**
 * Return size of multiline string. GetTextExtent() is supposed to do this,
 * but as of wxWidgets 3.3 it's broken on windows. On iOS it takes the text
 * as one line.
 *
 * Add some margin heuristics.
 */
static wxSize GetTextSize(wxWindow* window, const std::string text) {
  if (!IsWindows() && !IsIos()) {
    wxSize size =  window->GetTextExtent(text);
    return {size.x * 10 / 9, size.y *  5 / 4};
  }

  auto ss = std::stringstream(text);
  int width = 0;
  int height = 0;
  for (std::string line; std::getline(ss, line, '\n');) {
    auto size = window->GetTextExtent(line);
    width = std::max(width, size.x);
    height += window->GetCharHeight() ;
  }
  return {10* width / 9,  5 * height / 4};
}


namespace {

class ScrolledWindow : public wxScrolledWindow {
public:
  ScrolledWindow(wxWindow* parent, const std::string& info)
      : wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                         wxVSCROLL | wxHSCROLL) {

    SetScrollRate(10, 10);
    auto* vbox = new wxBoxSizer(wxVERTICAL);
    vbox->Add(new wxStaticText(this, wxID_ANY, info),
	       wxSizerFlags().Expand().Border());
    SetSizer(vbox);

    Layout();
    FitInside();
  }
};

}  // anonymous namespace

namespace libgui {

InfoFrame::InfoFrame(wxWindow* parent, const std::string& header,
                     const std::string& info)
    : wxFrame(parent, wxID_ANY, header) {


  auto* btn_sizer = new wxStdDialogButtonSizer();
  auto* ok_btn = new wxButton(this, wxID_CLOSE);
  ok_btn->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) { Hide(); });
  btn_sizer->SetAffirmativeButton(ok_btn);
  btn_sizer->Realize();

  auto* vbox = new wxBoxSizer(wxVERTICAL);
  vbox->Add(new ScrolledWindow(this, info), wxSizerFlags(1).Expand());
  vbox->Add(new wxStaticLine(this, wxID_ANY), wxSizerFlags().Expand());
  vbox->Add(btn_sizer, wxSizerFlags().Align(wxRIGHT).Expand().Border());

  wxSize size = GetTextSize(parent, info);
  SetInitialSize({size.x + 2 * GetCharWidth(), size.y + 2 * GetCharHeight()});

  Bind(wxEVT_CLOSE_WINDOW, [&](wxCloseEvent&) { Hide(); });

  SetSizer(vbox);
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
