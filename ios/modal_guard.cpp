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
 * iOS: a window under one that waits in ShowModal() takes no taps.
 *
 * wxQt shows a dialog before it makes it modal, and Qt blocks the other
 * windows only for a window that is modal when it is shown. So a sheet under
 * a modal question still takes taps: its OK closes it while the question
 * waits on the stack of one of its functions.
 *
 * A wxModalDialogHook notes which windows were open when a modal dialog
 * came, and the main window; sheet_window.cpp drops the touches on those
 * windows until it has gone. Windows the modal dialog opens itself work as
 * before.
 */

#include <iterator>
#include <utility>
#include <vector>

#include <QWidget>

#include <wx/app.h>
#include <wx/dialog.h>
#include <wx/modalhook.h>
#include <wx/weakref.h>

#include "sheet_window.h"

namespace {

struct Modal {
  wxDialog* dialog;
  std::vector<wxWeakRef<wxWindow>> below;  // open when it came
};
std::vector<Modal> g_modals;  // the last one is on top

bool IsMainFrame(wxWindow* w) {
  return wxTheApp && w == wxTheApp->GetTopWindow();
}

/**
 * The modal dialog that waits on top of w, or null. The main window (chart
 * and toolbar) is under every modal dialog that shows, as on the desktop:
 * its toolbar could hide the sheet that waits for the answer.
 */
wxDialog* ModalOver(wxWindow* w) {
  if (!w) return nullptr;
  if (IsMainFrame(w)) {
    wxDialog* top = g_modals.back().dialog;
    return top->IsShown() ? top : nullptr;
  }
  for (auto m = g_modals.rbegin(); m != g_modals.rend(); ++m) {
    if (m->dialog == w) return nullptr;
    for (const auto& b : m->below)
      if (b.get() == w) return g_modals.back().dialog;
  }
  return nullptr;
}

class ModalHook : public wxModalDialogHook {
protected:
  int Enter(wxDialog* dialog) override {
    Modal m{dialog, {}};
    for (wxWindow* t : wxTopLevelWindows)
      if (t != dialog && !IsMainFrame(t) && t->IsShown())
        m.below.emplace_back(t);
    g_modals.push_back(std::move(m));
    return wxID_NONE;
  }

  void Exit(wxDialog* dialog) override {
    for (auto m = g_modals.rbegin(); m != g_modals.rend(); ++m) {
      if (m->dialog == dialog) {
        g_modals.erase(std::next(m).base());
        break;
      }
    }
  }
};

}  // namespace

bool IosUnderModal(QWidget* window) {
  return !g_modals.empty() && window &&
         ModalOver(wxWindow::QtRetrieveWindowPointer(window));
}

bool IosIsModal(QWidget* window) {
  wxWindow* w = window ? wxWindow::QtRetrieveWindowPointer(window) : nullptr;
  for (const Modal& m : g_modals)
    if (m.dialog == w) return true;
  return false;
}

void IosStartModalGuard() { (new ModalHook)->Register(); }
