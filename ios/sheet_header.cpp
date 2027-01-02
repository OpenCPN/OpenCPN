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
 * iOS: the header bar of a sheet.
 *
 * A sheet gets a bar at the top, as on iOS: Cancel at the left, the title in
 * the middle and OK at the right. The buttons press the buttons the window
 * has itself (OK or Close, Cancel), so the window does what it does on the
 * desktop. The buttons the bar takes over are hidden; other buttons, such as
 * Help, stay. Short questions and messages, progress windows and windows
 * that only show something get no bar.
 */

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <vector>

#include <QApplication>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <wx/aui/floatpane.h>
#include <wx/bookctrl.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/combobox.h>
#include <wx/intl.h>
#include <wx/listbox.h>
#include <wx/listctrl.h>
#include <wx/progdlg.h>
#include <wx/radiobut.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/spinctrl.h>
#include <wx/statline.h>
#include <wx/textctrl.h>
#include <wx/treectrl.h>
#include <wx/weakref.h>
#include <wx/window.h>
#include <wx/wrapsizer.h>

#include "sheet_window.h"
#include "ui_look.h"

namespace {

constexpr char kTitleName[] = "ios_sheet_title";
constexpr char kTitleFull[] = "ios_title_full";
constexpr char kOkName[] = "ios_sheet_ok";
constexpr char kCancelName[] = "ios_sheet_cancel";
constexpr char kBalanceLeft[] = "ios_title_balance_l";
constexpr char kBalanceRight[] = "ios_title_balance_r";
// Set on a dialog that is shown as a message (gui/src/safe_mode_gui.cpp).
constexpr char kAlertProperty[] = "ocpnios_alert";
/** Property set on a short question or message shown as a card. */
constexpr char kCardProperty[] = "ios_card";
/** Property set on a card without fields, shown as an iOS alert. */
constexpr char kAlertCardProperty[] = "ios_alert_card";
/** Property set on an alert button with another button left of it. */
constexpr char kBesideProperty[] = "ios_alert_beside";

/** The label of a wx button without mnemonic and dots, for comparing. */
wxString PlainLabel(wxWindow* w) {
  wxString label = w->GetLabel();
  label.Replace("&", "");
  label.Replace("...", "");
  return label.Strip(wxString::both);
}

/** All buttons in w and below it, not in other top level windows. */
void CollectButtons(wxWindow* w, std::vector<wxButton*>& out) {
  for (wxWindow* c : w->GetChildren()) {
    if (c->IsTopLevel()) continue;
    if (auto* b = dynamic_cast<wxButton*>(c)) out.push_back(b);
    CollectButtons(c, out);
  }
}

/** True when the label of b is one of names, in English or translated. */
bool LabelIs(wxButton* b, std::initializer_list<const char*> names) {
  const wxString label = PlainLabel(b);
  for (const char* n : names)
    if (label.IsSameAs(n, false) || label.IsSameAs(wxGetTranslation(n), false))
      return true;
  return false;
}

/** True when b is on a page of a notebook or listbook in top. */
bool OnBookPage(wxButton* b, wxWindow* top) {
  for (wxWindow* p = b->GetParent(); p && p != top; p = p->GetParent())
    if (dynamic_cast<wxBookCtrlBase*>(p)) return true;
  return false;
}

/** True when the window has fields to fill in or choose. */
bool HasInputs(wxWindow* w) {
  for (wxWindow* c : w->GetChildren()) {
    if (c->IsTopLevel()) continue;
    if (dynamic_cast<wxCheckBox*>(c) || dynamic_cast<wxRadioButton*>(c) ||
        dynamic_cast<wxTextCtrl*>(c) || dynamic_cast<wxChoice*>(c) ||
        dynamic_cast<wxComboBox*>(c) || dynamic_cast<wxSpinCtrl*>(c) ||
        dynamic_cast<wxSpinCtrlDouble*>(c) || dynamic_cast<wxListBox*>(c) ||
        dynamic_cast<wxSlider*>(c) || dynamic_cast<wxListCtrl*>(c) ||
        dynamic_cast<wxTreeCtrl*>(c))
      return true;
    if (HasInputs(c)) return true;
  }
  return false;
}

/**
 * True when the window shows HTML text. Its size comes from the text, and
 * it can be nearly empty when it is first shown. With shown_only, only text
 * that is shown counts; a page of a book counts also when it is not the
 * selected one.
 */
bool HasHtmlText(wxWindow* w, bool shown_only = false) {
  if (!w) return false;
  const bool book = dynamic_cast<wxBookCtrlBase*>(w) != nullptr;
  for (wxWindow* c : w->GetChildren()) {
    if (c->IsTopLevel()) continue;
    if (shown_only && !book && !c->IsShown()) continue;
    // By class name: a plugin need not share the type info of the app.
    if (c->GetClassInfo() &&
        wxString(c->GetClassInfo()->GetClassName()) == "wxHtmlWindow")
      return true;
    if (HasHtmlText(c, shown_only)) return true;
  }
  return false;
}

/** Presses a wx button as a tap does: wxQt sends a wxEVT_BUTTON. */
void PressWxButton(wxButton* b) {
  if (!b) return;
  if (auto* qb = qobject_cast<QAbstractButton*>(b->GetHandle())) qb->click();
}

QString ToQString(const wxString& s) {
  return QString::fromUtf8(s.utf8_str().data());
}

/** A title in quotes ("'WatchDog'"): without them. */
QString TitleText(const QString& title) {
  if (title.size() > 2 && title.startsWith('\'') && title.endsWith('\''))
    return title.mid(1, title.size() - 2);
  return title;
}

/**
 * Keeps a header button in step with the wx button it presses: enabled when
 * that button is, and the wx button hidden when the window shows it again.
 */
class CoveredButton : public QObject {
public:
  CoveredButton(wxButton* covered, QWidget* header_button)
      : QObject(header_button), m_covered(covered), m_header(header_button) {
    header_button->setEnabled(covered->IsEnabled());
    if (QWidget* w = covered->GetHandle()) w->installEventFilter(this);
  }

  bool eventFilter(QObject*, QEvent* ev) override {
    if (!m_covered || !m_header) return false;
    if (ev->type() == QEvent::EnabledChange) {
      m_header->setEnabled(m_covered->IsEnabled());
    } else if (ev->type() == QEvent::Show) {
      wxWeakRef<wxButton> b(m_covered.get());
      QTimer::singleShot(0, this, [b]() {
        if (!b || !b->IsShown()) return;
        b->Hide();
        if (wxWindow* parent = b->GetParent()) parent->Layout();
      });
    }
    return false;
  }

private:
  wxWeakRef<wxButton> m_covered;
  QPointer<QWidget> m_header;
};

/** Style of a header bar and its title and buttons in the current look. */
QString HeaderStyle() {
  const IosUiColors c = IosUiLookColors(IosCurrentUiLook());
  // A button that cannot be pressed: the text colour, faint.
  QColor off = c.text;
  off.setAlphaF(0.3);
  return QString(
             "QWidget#%1 { background-color: %2; border-bottom: 1px solid %3; }"
             " QLabel#%4 { color: %5; background: transparent;"
             " font-size: 17px; font-weight: 600; }"
             " QPushButton { border: none; background: transparent;"
             " padding: 12px 16px; font-size: 18px; color: %6; }"
             " QPushButton:disabled { color: %8; }"
             " QPushButton#%7 { font-weight: 600; }")
      .arg(QLatin1String(kIosSheetHeader), c.background.name(), c.line.name(),
           QLatin1String(kTitleName), c.text.name(), c.tint.name(),
           QLatin1String(kOkName), off.name(QColor::HexArgb));
}

/**
 * Style of a short question or message: its own background and a border, so
 * it stands apart from the sheet or chart behind it.
 */
QString CardStyle() {
  const IosUiColors c = IosUiLookColors(IosCurrentUiLook());
  QColor edge = c.text;
  edge.setAlphaF(0.35);
  return QString(
             "QWidget[%1=\"true\"] { background-color: %2;"
             " border: 2px solid %3; }")
      .arg(QLatin1String(kCardProperty), c.background.name(),
           edge.name(QColor::HexArgb));
}

/**
 * Style of a short question or message without fields, as an iOS alert: no
 * border, the text in the middle, the buttons as text buttons with a thin
 * line above them, and between them when they stand side by side.
 */
QString AlertStyle() {
  const OcpnIosUiLook look = IosCurrentUiLook();
  const IosUiColors c = IosUiLookColors(look);
  QColor background = look == kUiLight  ? QColor(255, 255, 255)
                      : look == kUiDark ? QColor(44, 44, 46)
                                        : c.line;
  QColor line = look == kUiLight ? c.line : c.text;
  if (look != kUiLight) line.setAlphaF(0.35);
  return QString(
             "QWidget[%1=\"true\"] { background-color: %2; border: none; }"
             " QWidget[%1=\"true\"] QLabel { color: %3;"
             " background: transparent; qproperty-alignment: AlignCenter; }"
             " QWidget[%1=\"true\"] QPushButton { background: transparent;"
             " color: %4; border: none; border-top: 1px solid %5;"
             " border-radius: 0px; font-size: 17px; padding: 11px 8px; }"
             " QWidget[%1=\"true\"] QPushButton[%6=\"true\"] {"
             " border-left: 1px solid %5; }"
             " QWidget[%1=\"true\"] QPushButton:default { font-weight: 600; }"
             " QWidget[%1=\"true\"] QPushButton:pressed { background: %5; }")
      .arg(QLatin1String(kAlertCardProperty), background.name(), c.text.name(),
           c.tint.name(), line.name(QColor::HexArgb),
           QLatin1String(kBesideProperty));
}

/** The item that holds target in root or below it, and its sizer. */
wxSizerItem* ItemOf(wxSizer* root, wxSizer* target, wxSizer** holder) {
  for (wxSizerItem* it : root->GetChildren()) {
    if (!it->IsSizer()) continue;
    if (it->GetSizer() == target) {
      *holder = root;
      return it;
    }
    if (wxSizerItem* found = ItemOf(it->GetSizer(), target, holder))
      return found;
  }
  return nullptr;
}

/**
 * An iOS alert for a short question or message without fields: no line above
 * the buttons (the buttons have their own), the buttons over the full width
 * and against the edges of the window.
 */
void AlertLayout(QWidget* dialog, wxWindow* ww) {
  std::vector<wxWindow*> lines;
  std::function<void(wxWindow*)> find = [&](wxWindow* w) {
    for (wxWindow* c : w->GetChildren()) {
      if (c->IsTopLevel()) continue;
      if (dynamic_cast<wxStaticLine*>(c)) lines.push_back(c);
      find(c);
    }
  };
  find(ww);
  for (wxWindow* l : lines) l->Hide();
  std::vector<wxButton*> buttons;
  CollectButtons(ww, buttons);
  wxSizer* top = ww->GetSizer();
  const int sides = wxLEFT | wxRIGHT;
  for (wxButton* b : buttons) {
    wxSizer* s = b->GetContainingSizer();
    wxSizerItem* item = s ? s->GetItem(b) : nullptr;
    if (!item || !top) continue;
    const bool across =
        dynamic_cast<wxBoxSizer*>(s) &&
        static_cast<wxBoxSizer*>(s)->GetOrientation() == wxHORIZONTAL;
    item->SetFlag((item->GetFlag() & ~sides) | wxEXPAND);
    // Spaces between the buttons would break the lines.
    for (wxSizerItem* it : s->GetChildren())
      if (it->IsSpacer()) {
        it->SetProportion(0);
        it->AssignSpacer(0, 0);
      }
    if (across) {
      item->SetProportion(1);
      // A line left of each button that has one beside it.
      bool first = true;
      for (wxSizerItem* it : s->GetChildren()) {
        if (!it->IsWindow() || !it->IsShown()) continue;
        if (it->GetWindow() == b && !first && b->GetHandle())
          b->GetHandle()->setProperty(kBesideProperty, true);
        first = false;
      }
    }
    // Each sizer on the way up over the full width of its holder, the one in
    // the window's own sizer also on the bottom edge.
    wxSizer* holder = nullptr;
    while (s != top) {
      wxSizerItem* up = ItemOf(top, s, &holder);
      if (!up) break;
      int flag =
          (up->GetFlag() & ~wxALIGN_CENTER_HORIZONTAL & ~sides) | wxEXPAND;
      if (holder == top) flag &= ~wxBOTTOM;
      up->SetFlag(flag);
      s = holder;
    }
  }
  // No room on one side only: a space meant for an icon beside the text
  // would put the text off the middle.
  std::function<void(wxSizer*)> balance = [&](wxSizer* s) {
    for (wxSizerItem* it : s->GetChildren()) {
      const int side = it->GetFlag() & sides;
      if (side && side != sides) it->SetFlag(it->GetFlag() & ~sides);
      if (it->IsSizer()) balance(it->GetSizer());
    }
  };
  if (top) balance(top);
  dialog->setProperty(kAlertCardProperty, true);
  dialog->setStyleSheet(AlertStyle());
  // The buttons as high as their text in the style of the alert, and the
  // window as large as that needs.
  for (wxButton* b : buttons) {
    QWidget* q = b->GetHandle();
    if (!q) continue;
    q->ensurePolished();
    const QSize hint = q->sizeHint();
    b->SetMinSize(wxSize(b->GetMinSize().x, hint.height()));
  }
  ww->Layout();
  if (top) {
    const wxSize need = top->GetMinSize();
    const wxSize have = ww->GetClientSize();
    if (need.x > have.x || need.y > have.y) {
      const wxSize size(std::max(need.x, have.x), std::max(need.y, have.y));
      const wxPoint at = ww->GetPosition();
      ww->SetClientSize(size);
      // Keep the window in the middle where it was.
      ww->Move(at.x - (size.x - have.x) / 2, at.y - (size.y - have.y) / 2);
    }
  }
  QPointer<QWidget> guard(dialog);
  QTimer::singleShot(0, dialog, [guard]() {
    if (guard) IosRoundWindow(guard, 14);
  });
}

/** A text button for the header bar; bold for the confirming one. */
QPushButton* MakeHeaderButton(QWidget* header, const QString& text, bool bold) {
  auto* b = new QPushButton(text, header);
  b->setFlat(true);
  b->setCursor(Qt::PointingHandCursor);
  // At least the iOS tap target, and wide enough for the text in the font
  // of the style sheet (18 px), not the app font.
  QFont f = b->font();
  f.setPixelSize(18);
  if (bold) f.setWeight(QFont::DemiBold);
  const int width = QFontMetrics(f).horizontalAdvance(text) + 2 * 16 + 6;
  b->setMinimumSize(std::max(64, width), 44);
  // Return presses the bar's OK only, as set below; never Cancel.
  b->setAutoDefault(false);
  return b;
}

/** Shortens the title to the room it has, with an ellipsis at the end. */
void ElideTitle(QWidget* header) {
  auto* title = header->findChild<QLabel*>(kTitleName);
  if (!title) return;
  if (header->layout()) header->layout()->activate();
  // Measure in the font of the style sheet.
  title->ensurePolished();
  const QString full = title->property(kTitleFull).toString();
  const int room = std::max(40, title->width() - 4);
  const QString text =
      title->fontMetrics().elidedText(full, Qt::ElideRight, room);
  if (title->text() != text) title->setText(text);
}

void BalanceTitle(QWidget* header);

/** Shortens the title again when its room changes. */
class TitleResize : public QObject {
public:
  explicit TitleResize(QWidget* header) : QObject(header), m_header(header) {}

  bool eventFilter(QObject*, QEvent* ev) override {
    if (ev->type() == QEvent::Resize && m_header && !m_busy) {
      m_busy = true;
      BalanceTitle(m_header);
      ElideTitle(m_header);
      m_busy = false;
    }
    return false;
  }

private:
  QPointer<QWidget> m_header;
  bool m_busy = false;
};

/** The title in the header bar follows the title of the window. */
class TitleFollower : public QObject {
public:
  TitleFollower(QWidget* window, QWidget* header)
      : QObject(window), m_header(header) {}

  bool eventFilter(QObject* obj, QEvent* ev) override {
    if (ev->type() == QEvent::WindowTitleChange && m_header) {
      if (auto* title = m_header->findChild<QLabel*>(kTitleName)) {
        title->setProperty(
            kTitleFull, TitleText(static_cast<QWidget*>(obj)->windowTitle()));
        ElideTitle(m_header);
      }
    }
    return false;
  }

private:
  QPointer<QWidget> m_header;
};

/**
 * Keeps the title in the middle of the bar: an empty block next to the
 * title, on the side with the narrower buttons, so the buttons stay at the
 * edges of the bar.
 */
void BalanceTitle(QWidget* header) {
  auto* row = qobject_cast<QHBoxLayout*>(header->layout());
  auto* title = header->findChild<QWidget*>(kTitleName);
  if (!row || !title) return;
  auto block = [&](const char* name, bool before_title) {
    auto* b = header->findChild<QWidget*>(name);
    if (!b) {
      b = new QWidget(header);
      b->setObjectName(name);
      b->setAttribute(Qt::WA_TransparentForMouseEvents);
      const int at = row->indexOf(title);
      row->insertWidget(before_title ? at : at + 1, b, 0);
    }
    return b;
  };
  QWidget* left_block = block(kBalanceLeft, true);
  QWidget* right_block = block(kBalanceRight, false);
  int left = 0;
  int right = 0;
  bool after = false;
  for (int i = 0; i < row->count(); i++) {
    QWidget* x = row->itemAt(i)->widget();
    if (!x) continue;
    if (x->objectName() == kTitleName) {
      after = true;
      continue;
    }
    if (x == left_block || x == right_block || x->isHidden()) continue;
    const int w = std::max(x->sizeHint().width(), x->minimumWidth());
    (after ? right : left) += w + row->spacing();
  }
  // A title that does not fit in the middle may use the empty side.
  int pad_left = std::max(0, right - left);
  int pad_right = std::max(0, left - right);
  if (auto* label = qobject_cast<QLabel*>(title)) {
    label->ensurePolished();
    const QMargins m = row->contentsMargins();
    const int room = header->width() - m.left() - m.right() -
                     2 * std::max(left, right) - 2 * row->spacing();
    const int need = label->fontMetrics().horizontalAdvance(
        label->property(kTitleFull).toString());
    if (header->width() > 0 && need > room) pad_left = pad_right = 0;
  }
  left_block->setFixedWidth(pad_left);
  right_block->setFixedWidth(pad_right);
}

/** Places the header bar at the top of a dialog, over the full width. */
void PlaceHeader(QWidget* dialog, QWidget* header) {
  header->setGeometry(0, 0, dialog->width(), kIosHeaderHeight);
  header->raise();
  ElideTitle(header);
}

}  // namespace

void IosEnsureSheetHeader(QWidget* dialog) {
  // Dialogs, and frames with a title (the Data Monitor is a wxFrame).
  const Qt::WindowType type = dialog->windowType();
  if (type != Qt::Dialog && type != Qt::Window && type != Qt::Tool) return;
  if (type != Qt::Dialog &&
      (IosIsMainWindow(dialog) || dialog->windowTitle().isEmpty()))
    return;
  // Windows without a border, such as OpenCPN's tooltips.
  if (dialog->windowFlags() & Qt::FramelessWindowHint) return;
  if (dialog->property(kIosSheetKind).isValid()) return;
  if (dialog->findChild<QWidget*>(kIosSheetHeader)) return;
  // A window with a header row of its own (Options): a sheet without a bar.
  if (dialog->property(kIosOwnHeader).toBool()) {
    dialog->setProperty(kIosSheetKind, kIosSheetFull);
    return;
  }

  wxWindow* ww = wxWindow::QtRetrieveWindowPointer(dialog);
  // Qt's own windows (QMessageBox, also inside a wxMessageDialog), progress
  // windows and messages stay as they are.
  if (!ww || qobject_cast<QMessageBox*>(dialog) ||
      dynamic_cast<wxGenericProgressDialog*>(ww) ||
      dialog->property(kAlertProperty).toBool()) {
    dialog->setProperty(kIosSheetKind, kIosSheetNone);
    return;
  }
  // A very small window is looked at again when it shows next time; one with
  // HTML text gets its size from the text and is small while still empty.
  if ((dialog->width() < 120 || dialog->height() < 80) && !HasHtmlText(ww))
    return;

  std::vector<wxButton*> buttons;
  CollectButtons(ww, buttons);
  wxButton* ok = nullptr;
  wxButton* close = nullptr;
  wxButton* cancel = nullptr;
  bool question = false;
  int oks = 0;
  for (wxButton* b : buttons) {
    // Only the buttons of the window itself, not those on a page of a book.
    if (OnBookPage(b, ww)) continue;
    const int id = b->GetId();
    if (id == wxID_YES || id == wxID_NO || LabelIs(b, {"Yes", "No"}))
      question = true;
    if (id == wxID_OK || LabelIs(b, {"OK", "Ok"})) oks++;
    if (!ok && (id == wxID_OK || LabelIs(b, {"OK", "Ok"})))
      ok = b;
    else if (!close && (id == wxID_CLOSE || LabelIs(b, {"Close", "Done"})))
      close = b;
    else if (!cancel && (id == wxID_CANCEL || LabelIs(b, {"Cancel"})))
      cancel = b;
  }
  // Several OK buttons (one per notification) are not the window's own.
  if (oks > 1) ok = nullptr;
  wxButton* done = ok ? ok : close;

  // A short question or message with its own buttons stays as it is: small,
  // the buttons at the bottom.
  const QRect avail = IosUsableArea(dialog);
  const bool small = avail.isValid() &&
                     dialog->height() < avail.height() * 45 / 100 &&
                     !HasInputs(ww) && !HasHtmlText(ww, true);
  if (question || (small && (done || cancel) && type == Qt::Dialog)) {
    dialog->setProperty(kIosSheetKind, kIosSheetNone);
    // With fields to fill in (GRIB's request), only the card: wider buttons
    // and the text in the middle would not suit those.
    if (HasInputs(ww)) {
      dialog->setProperty(kCardProperty, true);
      dialog->setStyleSheet(CardStyle());
    } else {
      AlertLayout(dialog, ww);
    }
    return;
  }

  // Room for the bar: a dialog gets an empty row at the top of its sizer, a
  // frame (QMainWindow) gets the bar as its menu widget. Without either,
  // there is no room.
  auto* mw = qobject_cast<QMainWindow*>(dialog);
  wxSizer* sizer = ww->GetSizer();
  if (!mw && !sizer) {
    dialog->setProperty(kIosSheetKind, kIosSheetNone);
    return;
  }
  // A floating pane, and a frame that only shows something (no buttons, no
  // fields): it keeps its own size and place over the chart.
  if (dynamic_cast<wxAuiFloatingFrame*>(ww) ||
      (type != Qt::Dialog && buttons.empty() && !HasInputs(ww))) {
    dialog->setProperty(kIosSheetKind, kIosSheetFloating);
    return;
  }

  auto* header = new QWidget(dialog);
  header->setObjectName(kIosSheetHeader);
  header->setAttribute(Qt::WA_StyledBackground, true);
  header->setFixedHeight(kIosHeaderHeight);
  header->setStyleSheet(HeaderStyle());
  auto* row = new QHBoxLayout(header);
  row->setContentsMargins(6, 10, 6, 4);
  QPointer<QWidget> guard(dialog);

  // Cancel only when the window has one: closing the window instead could
  // keep what was changed. A window with only Close gets only OK.
  if (cancel) {
    auto* b = MakeHeaderButton(header, ToQString(_("Cancel")), false);
    b->setObjectName(kCancelName);
    wxWeakRef<wxButton> target(cancel);
    QObject::connect(b, &QPushButton::clicked, dialog, [guard, target]() {
      if (!guard) return;
      if (target)
        PressWxButton(target.get());
      else
        guard->close();
    });
    new CoveredButton(cancel, b);
    row->addWidget(b, 0);
  }

  const QString title_text = TitleText(dialog->windowTitle());
  auto* title = new QLabel(title_text, header);
  title->setObjectName(kTitleName);
  title->setProperty(kTitleFull, title_text);
  title->setAlignment(Qt::AlignCenter);
  title->setMinimumWidth(10);
  title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  title->setAttribute(Qt::WA_TransparentForMouseEvents);
  title->installEventFilter(new TitleResize(header));
  dialog->installEventFilter(new TitleFollower(dialog, header));
  row->addWidget(title, 1);

  // OK presses OK, else Close, else closes the window. A window with Cancel
  // but no OK or Close (Send to GPS) keeps its own buttons for that.
  if (done || !cancel) {
    auto* b = MakeHeaderButton(header, ToQString(_("OK")), true);
    b->setObjectName(kOkName);
    // Return pressed the default button, which is now hidden.
    auto* hidden =
        done ? qobject_cast<QPushButton*>(done->GetHandle()) : nullptr;
    if (hidden && (hidden->isDefault() || hidden->autoDefault()))
      b->setDefault(true);
    wxWeakRef<wxButton> target(done);
    QObject::connect(b, &QPushButton::clicked, dialog, [guard, target]() {
      if (!guard) return;
      if (target) {
        PressWxButton(target.get());
        return;
      }
      guard->close();
      // A window that ignores the close event (chart display options) is
      // hidden by Qt while wx keeps it marked as shown, so the next Show()
      // does nothing; hide it in wx too.
      wxWindow* win = wxWindow::QtRetrieveWindowPointer(guard.data());
      if (win && guard->isHidden()) win->Hide();
    });
    if (done) new CoveredButton(done, b);
    row->addWidget(b, 0);
  }
  BalanceTitle(header);

  // The buttons the bar takes over are hidden; others (Help) stay.
  if (done) done->Hide();
  if (cancel) cancel->Hide();

  if (mw) {
    // A menu bar of the frame itself stays below the bar. setMenuWidget()
    // would delete it, while wx and plugins still use it.
    QWidget* old_menu = mw->menuWidget();
    if (old_menu) {
      if (QLayout* layout = mw->layout()) layout->setMenuBar(nullptr);
      auto* holder = new QWidget;
      auto* column = new QVBoxLayout(holder);
      column->setContentsMargins(0, 0, 0, 0);
      column->setSpacing(0);
      column->addWidget(header);
      column->addWidget(old_menu);
      mw->setMenuWidget(holder);
    } else {
      mw->setMenuWidget(header);
    }
    ww->Layout();
    QPointer<QWidget> header_guard(header);
    QTimer::singleShot(0, header, [header_guard]() {
      if (header_guard) ElideTitle(header_guard);
    });
  } else {
    // An empty row at the top of a sizer that is a plain column. Any other
    // sizer (a grid) goes into a new column below an empty row: in a grid
    // the row would become a cell.
    // A group without a border at the very top gets a little room below the
    // bar.
    int extra = 0;
    if (sizer->GetItemCount() > 0) {
      wxSizerItem* first = sizer->GetItem(static_cast<size_t>(0));
      if (first && first->IsSizer() &&
          dynamic_cast<wxStaticBoxSizer*>(first->GetSizer()) &&
          !((first->GetFlag() & wxTOP) && first->GetBorder() > 0))
        extra = 8;
    }
    auto* box = dynamic_cast<wxBoxSizer*>(sizer);
    if (box && box->GetOrientation() == wxVERTICAL &&
        !dynamic_cast<wxStaticBoxSizer*>(sizer) &&
        !dynamic_cast<wxWrapSizer*>(sizer)) {
      sizer->Prepend(0, kIosHeaderHeight + extra);
    } else {
      auto* outer = new wxBoxSizer(wxVERTICAL);
      ww->SetSizer(outer, false);
      outer->AddSpacer(kIosHeaderHeight + extra);
      outer->Add(sizer, 1, wxEXPAND);
    }
    ww->Layout();
    dialog->resize(dialog->width(),
                   dialog->height() + kIosHeaderHeight + extra);
    PlaceHeader(dialog, header);
  }
  header->show();
  dialog->setProperty(kIosSheetKind, kIosSheetFull);
  const QSize wanted = dialog->property(kIosWantedSize).toSize();
  if (wanted.isValid())
    dialog->setProperty(
        kIosWantedSize,
        QSize(wanted.width(), wanted.height() + kIosHeaderHeight));
}

void IosPlaceSheetHeader(QWidget* window) {
  auto* header = window->findChild<QWidget*>(kIosSheetHeader);
  if (!header) return;
  if (header->parentWidget() == window) {
    PlaceHeader(window, header);
  } else {
    // In a frame the layout places the bar; shorten the title once it has.
    QPointer<QWidget> guard(header);
    QTimer::singleShot(0, header, [guard]() {
      if (guard) ElideTitle(guard);
    });
  }
}

void IosRestyleSheetHeaders() {
  const QString style = HeaderStyle();
  for (QWidget* top : QApplication::topLevelWidgets())
    if (auto* header = top->findChild<QWidget*>(kIosSheetHeader))
      if (header->styleSheet() != style) header->setStyleSheet(style);
  const QString card = CardStyle();
  for (QWidget* top : QApplication::topLevelWidgets())
    if (top->property(kCardProperty).toBool() && top->styleSheet() != card)
      top->setStyleSheet(card);
  const QString alert = AlertStyle();
  for (QWidget* top : QApplication::topLevelWidgets())
    if (top->property(kAlertCardProperty).toBool() &&
        top->styleSheet() != alert)
      top->setStyleSheet(alert);
}
