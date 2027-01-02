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
 * iOS: the Options dialog as a list of categories.
 */

#include "gl_headers.h"  // Must come before anything using GL stuff

#include <QWidget>
#include <QWindow>

#include <wx/wx.h>
#include <wx/listbook.h>
#include <wx/listctrl.h>

#include "ios_gui_hooks.h"
#include "options.h"
#include "sheet_window.h"

namespace {

const char* const kHeaderName = "ios_options_header";

// The listbook shows its list of categories above the page of the selected
// category, which leaves a phone little room for either. With this header
// row the dialog shows one of the two: the list, or the page with a back
// button above it.
class OptionsHeader : public wxPanel {
public:
  OptionsHeader(options* dialog, int border);
  /** Shows the list of categories (true) or the page of the selected one. */
  void ShowList(bool list);

private:
  /** Updates the header row and lets the list or the page fill the book. */
  void ApplyLayout();

  options* m_dialog;
  wxListbook* m_book;
  wxBoxSizer* m_sizer;
  wxButton* m_back;
  wxStaticText* m_title;
  bool m_list_mode = true;
};

OptionsHeader::OptionsHeader(options* dialog, int border)
    : wxPanel(dialog, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0,
              kHeaderName),
      m_dialog(dialog),
      m_book(dialog->m_pListbook) {
  // The first item keeps the row below the status bar, see ApplyLayout().
  m_sizer = new wxBoxSizer(wxVERTICAL);
  m_sizer->AddSpacer(0);
  auto* row = new wxBoxSizer(wxHORIZONTAL);
  m_back = new wxButton(this, wxID_ANY, _("Back"));
  m_back->Hide();
  m_title = new wxStaticText(this, wxID_ANY, "");
  row->Add(m_back, wxSizerFlags().Border(wxRIGHT, border));
  row->Add(m_title, wxSizerFlags(1).Center());
  m_sizer->Add(row, wxSizerFlags().Expand());
  SetSizer(m_sizer);

  m_back->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowList(true); });
  // A tap on a category opens its page, also when it is the selected one.
  wxListView* list = m_book->GetListView();
  list->Bind(wxEVT_LEFT_UP, [this, list](wxMouseEvent& event) {
    event.Skip();
    int flags = 0;
    if (list->HitTest(event.GetPosition(), flags) != wxNOT_FOUND)
      CallAfter(&OptionsHeader::ShowList, false);
  });
  // The listbook places its list and page again when its size or its
  // selection changes.
  m_book->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
    event.Skip();
    CallAfter(&OptionsHeader::ApplyLayout);
  });
  m_book->Bind(wxEVT_LISTBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent& event) {
    event.Skip();
    CallAfter(&OptionsHeader::ApplyLayout);
  });
}

void OptionsHeader::ShowList(bool list) {
  m_list_mode = list;
  ApplyLayout();
}

void OptionsHeader::ApplyLayout() {
  const int sel = m_book->GetSelection();
  wxString title;
  if (!m_list_mode && sel != wxNOT_FOUND) title = m_book->GetPageText(sel);
  title.Replace("\n", " ");  // some names have two lines in the list
  // The top of the dialog is under the status bar: keep the row inside the
  // safe area of its window.
  int inset = 0;
  if (QWidget* widget = m_dialog->GetHandle())
    if (QWindow* window = widget->windowHandle())
      inset = window->safeAreaMargins().top();
  wxSizerItem* top = m_sizer->GetItem(static_cast<size_t>(0));
  if (top->GetMinSize().y != inset || m_back->IsShown() == m_list_mode ||
      m_title->GetLabel() != title) {
    top->AssignSpacer(0, inset);
    m_back->Show(!m_list_mode);
    m_title->SetLabel(title);
    m_dialog->Layout();
    Layout();
  }
  wxListView* list = m_book->GetListView();
  wxWindow* page = m_book->GetCurrentPage();
  const wxSize size = m_book->GetClientSize();
  wxWindow* shown = m_list_mode ? static_cast<wxWindow*>(list) : page;
  wxWindow* hidden = m_list_mode ? page : static_cast<wxWindow*>(list);
  if (hidden) hidden->Hide();
  if (shown) {
    shown->SetSize(0, 0, size.x, size.y);
    if (m_list_mode) list->SetColumnWidth(0, wxLIST_AUTOSIZE);
    shown->Show();
  }
}

}  // namespace

void IosOptionsCreateHeader(options* dialog, wxSizer* sizer, int border) {
  // This header row takes the place of the sheet's header bar.
  if (QWidget* widget = dialog->GetHandle())
    widget->setProperty(kIosOwnHeader, true);
  sizer->Add(new OptionsHeader(dialog, border),
             wxSizerFlags().Expand().Border(wxALL, border));
}

void IosOptionsShowList(options* dialog) {
  // After the pending events, when the dialog has its size.
  if (auto* header =
          dynamic_cast<OptionsHeader*>(dialog->FindWindow(kHeaderName)))
    header->CallAfter(&OptionsHeader::ShowList, true);
}
