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
 * iOS: the layout of the About dialog.
 */

#include <wx/wx.h>
#include <wx/hyperlink.h>

#include "about_frame_impl.h"

void AboutFrameImpl::IosLayout() {
  // On an iPhone the logo takes a third of the width, and the text next to it
  // is cut off.
  m_bitmapLogo->Hide();
  // The log file link opens nothing on iOS; the config file row goes with it.
  m_staticTextLogfile->Hide();
  m_hyperlinkLogFile->Hide();
  m_staticTextIniFile->Hide();
  m_hyperlinkIniFile->Hide();
  // The white links of the bottom panel got a light background of their own.
  for (wxHyperlinkCtrl* link :
       {m_hyperlinkWebsite, m_hyperlinkHelp, m_hyperlinkLicense}) {
    link->SetBackgroundColour(m_panelMainLinks->GetBackgroundColour());
    // A visited link turned purple, hard to read on the grey panel.
    link->SetVisitedColour(link->GetNormalColour());
  }
  Layout();
}
