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

#ifndef OcpN_HElp_uTiLS_h
#define OcpN_HElp_uTiLS_h


#include <wx/button.h>
#include <wx/frame.h>

namespace libgui {
/**
 * Help button displaying some text in a secondary window
 * Typical usage:
 *
 *     auto help_btn = new HelpButton(this, "short header"
 *                                    "long, multiline help");
 *
 * \note: Can not be used in a modal dialog
 *
 * \ingroup UI-tools
 */
class HelpButton : public wxButton {
public:
  HelpButton(wxWindow* parent, const std::string& header,
             const std::string& info);

private:
  wxFrame* m_info_frame;
};

class InfoFrame : public wxFrame {
public:
  explicit InfoFrame(wxWindow* parent, const std::string& header,
                     const std::string& info);
};

}  // namespace


#endif   //  OcpN_HElp_uTiLS_h
