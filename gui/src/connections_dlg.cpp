/***************************************************************************
 *   Copyright (C) 2025 Alec Leamas                                        *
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

/**
 * \file
 *
 * Implement connections_dlg.h --  %Options | %Connections GUI
 */

#include <array>
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include <wx/arrstr.h>
#include <wx/bitmap.h>
#include <wx/grid.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/textctrl.h>
#include <wx/window.h>

#include "libgui/expand_panel.h"

#include "model/base_platform.h"
#include "model/comm_drv_factory.h"
#include "model/comm_util.h"
#include "model/config_vars.h"
#include "model/conn_params.h"
#include "model/conn_states.h"
#include "model/gui_events.h"
#include "model/notification_manager.h"

#include "connections_dlg.h"

#include "color_handler.h"
#include "color_types.h"
#include "connection_edit.h"
#include "conn_edit_commons.h"
#include "conn_params_panel.h"
#include "gui_lib.h"
#include "navutil.h"
#include "options.h"
#include "priority_gui.h"
#include "std_filesystem.h"

#ifdef __OCPN__IOS__
#include "model/gui.h"
#include "ios_gui_hooks.h"
#endif

static constexpr auto TopScrollWindowName = "TopScroll";

static const std::string kInfoHeader = _("OpenCPN help");
static const std::string kInfo = _(R"---(
Normally OpenCPN sends the RMB (distance and heading to waypoint
etc) and RMC (position, heading etc.) sentences when there is an
active waypoint. The talker ID is by default EC.

In certain cases these messages (ECRMB and ECRMC) are required
also when there is no active waypoint. This option enables this.

Obviously, this option carries risks for vessels which have an
autopilot which is not engaged manually -- the "fake" RMB messages
could possibly initiate the autopilot in dangerous ways.

Devices needing this includes the NASA Clipper GPS Repeater. In this
case the output must also be filtered so that ECRMB and ECRMC are
the only transmitted messages.
)---");

static const std::string kInterfaceExistsMessage =
    _("Warning: A driver using this interface already exists.");

static wxString UtfArrowDown() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\u25bc"));
}
static wxString UtfCheckMark() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\u2713"));
}
static wxString UtfGear() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\u2699"));
}
static wxString UtfFilledCircle() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\u25cf"));
}
static wxString UtfOpenCircle() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\u25c8"));
}
static wxString UtfMiddleDot() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\u00b7"));
}
static wxString UtfWastebasket() {
  return wxString::FromUTF8(reinterpret_cast<const char*>(u8"\U0001f5d1"));
}

static bool IsWindows() {
  return wxPlatformInfo::Get().GetOperatingSystemId() & wxOS_WINDOWS;
}

static bool IsAndroid() {
#ifdef ANDROID
  return true;
#else
  return false;
#endif
}

static bool IsIos() {
#ifdef __OCPN__IOS__
  return true;
#else
  return false;
#endif
}

static std::string BitsToDottedMask(const unsigned bits) {
  const uint32_t mask = 0xffffffff << (32 - bits);
  std::stringstream ss;
  ss << ((mask & 0xff000000) >> 24) << ".";
  ss << ((mask & 0x00ff0000) >> 16) << ".";
  ss << ((mask & 0x0000ff00) >> 8) << ".";
  ss << (mask & 0x000000ff);
  return ss.str();
}

static ConnectionParams* FindConnectionByIface(const ConnectionParams* new_cp) {
  for (const auto& cp : TheConnectionParams()) {
    if (cp->type != new_cp->type) continue;
    switch (cp->type) {
      case SERIAL:
        if (cp->serial_port != new_cp->serial_port) continue;
        return cp;
        break;
      case NETWORK:
        if (cp->net_protocol != new_cp->net_protocol) continue;
        if (cp->network_address != new_cp->network_address) continue;
        if (cp->network_port != new_cp->network_port) continue;
        return cp;
        break;
      case INTERNAL_GPS:
      case INTERNAL_BT:
        return cp;
        break;
      case SOCKETCAN:
        if (cp->socket_can_port != new_cp->socket_can_port) continue;
        return cp;
        break;
      case CANABLE:
        if (cp->serial_port != new_cp->serial_port) continue;
        return cp;
        break;
      default:
        continue;
    }
  }
  return nullptr;
}

namespace {

/**
 * Custom renderer class for rendering ENABLE in a grid cell.
 * Allows setting of rendered Icon size
 */
class BitmapEnableCellRenderer : public wxGridCellBoolRenderer {
public:
  BitmapEnableCellRenderer(int _size, ColorScheme cs) : size(_size), m_cs(cs) {}

  [[nodiscard]] BitmapEnableCellRenderer* Clone() const override {
    return new BitmapEnableCellRenderer(size, m_cs);
  }

  wxSize GetBestSize(wxGrid& grid, wxGridCellAttr& attr, wxDC& dc, int row,
                     int col) override {
    return {size, size};
  }

private:
  int size;
  ColorScheme m_cs;
};

/** std::sort support: Compare two ConnectionParams w r t given column */
class ConnCompare {
public:
  explicit ConnCompare(int col) : m_col(col) {}

  bool operator()(const ConnectionParams* p1,
                  const ConnectionParams* p2) const {
    switch (m_col) {
      case 0:
        return static_cast<int>(p1->is_enabled) >
               static_cast<int>(p2->is_enabled);
      case 1:
        return p1->GetCommProtocol() < p2->GetCommProtocol();
      case 2:
        return p1->GetPortDirectionValueStr() < p2->GetPortDirectionValueStr();
      case 3:
        return p1->GetStrippedDSPort() < p2->GetStrippedDSPort();
      default:
        return false;
    }
  }

private:
  const int m_col;
};

/**
 * Interface implemented by widgets supporting Apply and Cancel.
 */
class ApplyCancel {
public:
  /**
   * Destroy the Apply Cancel object.
   */
  virtual ~ApplyCancel() = default;

  /** Make values set by user actually being used. */
  virtual void Apply() = 0;

  /**
   * Restore values modified by user to their pristine state, often in a global.
   */
  virtual void Cancel() = 0;
};

/** The "Add new connection" button */
class AddConnectionButton final : public wxButton {
public:
  AddConnectionButton(wxWindow* parent, obs::EventVar& evt_add_connection,
                      const std::function<void(ConnectionParams* p,
                                               bool editing)>& _start_edit_conn)
      : wxButton(parent, wxID_ANY, _("Add new connection...")),
        m_evt_add_connection(evt_add_connection),
        m_start_edit_conn(_start_edit_conn) {
    Bind(wxEVT_COMMAND_BUTTON_CLICKED,
         [&](wxCommandEvent&) { OnAddConnection(); });
  }

private:
  void OnAddConnection() const { m_start_edit_conn(nullptr, false); }

  obs::EventVar& m_evt_add_connection;
  std::function<void(ConnectionParams* p, bool editing)> m_start_edit_conn;
};

/** Grid with existing connections: type, port, status, etc. */
class Connections final : public wxGrid {
public:
  Connections(wxWindow* parent,
              const std::vector<ConnectionParams*>& connections,
              obs::EventVar& on_conn_update,
              const std::function<void(ConnectionParams* p, bool editing)>&
                  on_edit_conn)
      : wxGrid(parent, wxID_ANY),
        m_connections(connections),
        m_header_column_widths({0, 0, 0, 0, 0, 0, 0}),
        m_last_tooltip_cell(100),
        m_cs(GLOBAL_COLOR_SCHEME_DAY),
        m_on_conn_delete(on_conn_update),
        m_on_edit_conn(on_edit_conn) {
    ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_NEVER);
    SetTable(new wxGridStringTable(), true);
    GetTable()->AppendCols(8);
    HideCol(7);
    if (IsAndroid()) {
      SetDefaultRowSize(wxWindow::GetCharHeight() * 2);
      SetColLabelSize(wxWindow::GetCharHeight() * 2);
    } else if (IsIos()) {
      // A list instead of a table, to fit a phone: no column headers, and
      // room for two lines per row.
      SetDefaultRowSize(2 * wxWindow::GetCharHeight() + 18);
      SetColLabelSize(0);
    }
    static const std::array<wxString, 7> headers = {
        "", _("Protocol") + "  ", _("In/Out"), _("Data port"), _("Status"), "",
        ""};
    int ic = 0;
    for (auto hdr = headers.begin(); hdr != headers.end(); hdr++, ic++) {
      SetColLabelValue(static_cast<int>(hdr - headers.begin()), *hdr);
      unsigned col_width = hdr->Length() * wxWindow::GetCharWidth();
      col_width = wxMax(col_width, 6 * wxWindow::GetCharWidth());
      m_header_column_widths[ic] = static_cast<int>(col_width);
      SetColSize(ic, static_cast<int>(col_width));
    }

    if (IsWindows()) {
      SetLabelBackgroundColour(GetGlobalColor("DILG1"));
      SetLabelTextColour(GetGlobalColor("DILG3"));
    }
    HideRowLabels();
    if (IsIos()) {
      // Protocol and direction are shown below the data port in column 1,
      // so columns 2 and 3 are hidden. IosLayoutColumns() gives column 1 the
      // width that is left.
      HideCol(2);
      HideCol(3);
      // No edit column: a tap on the row edits it, see OnClickCell().
      HideCol(5);
      // The state is a word below the name too, see OnConnectionChange().
      HideCol(4);
      // No delete column: a swipe to the left over the row shows a delete
      // button.
      HideCol(6);
      // No grid lines: the cell renderers draw the line under a row.
      EnableGridLines(false);
      // The switch at the right end of the row.
      SetColPos(0, GetNumberCols() - 1);
      // No grid cursor: a frame around the cell that was tapped last.
      SetCellHighlightPenWidth(0);
      SetCellHighlightROPenWidth(0);
      // A minimum width, so that the list also follows a page that gets
      // narrower: its best width is the width it has.
      SetMinSize(wxSize(
          GetColSize(0) + GetColSize(4) + GetColSize(5) + GetColSize(6) + 100,
          -1));
      Bind(wxEVT_SIZE, [&](wxSizeEvent& ev) {
        ev.Skip();
        CallAfter(&Connections::IosLayoutColumns);
      });
    }
    SetColAttributes(parent);

    OnColorChange();
    ReloadGrid(connections);
    DisableDragColSize();
    DisableDragRowSize();
    wxWindow::Show(GetNumberRows() > 0);

    GetGridWindow()->Bind(wxEVT_MOTION, [&](wxMouseEvent& ev) {
      OnMouseMove(ev);
      ev.Skip();
    });
    GetGridWindow()->Bind(wxEVT_MOUSEWHEEL,
                          [&](wxMouseEvent& ev) { OnWheel(ev); });
    // wxGridEvent.GetCol() and GetRow() are not const until wxWidgets 3.2
    Bind(wxEVT_GRID_LABEL_LEFT_CLICK,
         [&](wxGridEvent& ev) { HandleSort(ev.GetCol()); });
#ifdef __OCPN__IOS__
    // iOS: on a tap, not when the finger goes down.
    ocpnios_BindCellTap(
        this, [&](int row, int col) { OnClickCell(row, col); },
        [&](int row) { HandleDelete(row); });
#else
    Bind(wxEVT_GRID_CELL_LEFT_CLICK,
         [&](wxGridEvent& ev) { OnClickCell(ev.GetRow(), ev.GetCol()); });
#endif
    Bind(wxEVT_PAINT, [&](wxPaintEvent& ev) {
      SetColAttributes(dynamic_cast<const wxWindow*>(ev.GetEventObject()));
      ev.Skip();
    });
    Bind(wxEVT_SYS_COLOUR_CHANGED,
         [&](wxSysColourChangedEvent& ev) { OnColorChange(ev); });
    conn_change_lstnr.Init(
        m_conn_states.evt_conn_status_change,
        [&](ObservedEvt&) { OnConnectionChange(m_connections); });
  }

  void SetColorScheme(const ColorScheme cs) {
    m_cs = cs;
    ReloadGrid(m_connections);
  }

  void OnColorChange() {
    auto foreground = wxSystemSettings::GetColour(wxSYS_COLOUR_MENUTEXT);
    auto background = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
    SetLabelBackgroundColour(background);
    SetLabelTextColour(foreground);
    for (int row = 0; row <= GetNumberRows(); row++) {
      for (int col = 0; col < 7; col++) {
        SetCellBackgroundColour(row, col, background);
        SetCellTextColour(row, col, foreground);
      }
    }
  }

  void OnColorChange(wxSysColourChangedEvent& ev) {
    OnColorChange();
    ev.Skip();
  }

  /** Mouse wheel: scroll the TopScroll window */
  void OnWheel(wxMouseEvent& ev) const {
    if (!IsShown()) {
      ev.Skip();
      return;
    }
    auto w =
        dynamic_cast<wxScrolledWindow*>(FindWindowByName(TopScrollWindowName));
    if (!w) return;
    int xpos;
    int ypos;
    w->GetViewStart(&xpos, &ypos);
    int x;
    int y;
    w->GetScrollPixelsPerUnit(&x, &y);
    // Not sure where the factor "4" comes from...
    const int dir = ev.GetWheelRotation();
    w->Scroll(-1, ypos - dir / y / 4);
  }

  /** Reload grid using data from given list of connections. */
  void ReloadGrid(const std::vector<ConnectionParams*>& connections) {
    ClearGrid();

    for (auto it = connections.begin(); it != connections.end(); ++it) {
      const auto row = static_cast<int>(it - connections.begin());
      EnsureRows(row);
      SetCellValue(row, 0, (*it)->is_enabled ? "1" : "");
      if ((*it)->is_enabled)
        m_tooltips[row][0] = _("Enabled, click to disable");
      else
        m_tooltips[row][0] = _("Disabled, click to enable");
      std::string protocol = NavAddr::BusToString((*it)->GetCommProtocol());
      if (IsIos())
        SetCellValue(row, 1,
                     wxString((*it)->GetStrippedDSPort()) + "\n" + protocol +
                         "  " + UtfMiddleDot() + "  " +
                         (*it)->GetPortDirectionValueStr());
      else
        SetCellValue(row, 1, protocol);
      SetCellValue(row, 2, (*it)->GetPortDirectionValueStr());
      SetCellValue(row, 3, (*it)->GetStrippedDSPort());
      m_tooltips[row][3] = (*it)->user_comment;
      SetCellValue(row, 5, UtfGear());
      m_tooltips[row][5] = _("Edit connection");
      SetCellValue(row, 6, UtfWastebasket());
      m_tooltips[row][6] = _("Delete connection");
      SetCellValue(row, 7, (*it)->GetKey());

      if (IsAndroid()) {
        wxString sp(protocol);
        unsigned size = sp.Length() * wxWindow::GetCharWidth();
        m_header_column_widths[1] = std::max(m_header_column_widths[1], size);
        size = (*it)->GetPortDirectionValueStr().Length() *
               wxWindow::GetCharWidth();
        m_header_column_widths[2] = std::max(m_header_column_widths[2], size);
        sp = wxString((*it)->GetStrippedDSPort());
        size = sp.Length() * wxWindow::GetCharWidth();
        m_header_column_widths[3] = std::max(m_header_column_widths[3], size);
      }
    }
    OnConnectionChange(m_connections);
    OnColorChange();

    if (IsIos()) {
      IosLayoutColumns();
    } else if (IsAndroid()) {
      int ic = 0;
      for (auto val : m_header_column_widths) {
        SetColSize(ic, static_cast<int>(val));
        ic++;
      }
    } else
      AutoSize();
  }

  /** iOS: give column 1 the width that the other columns leave. */
  void IosLayoutColumns() {
    int rest = GetClientSize().x;
    for (int col : {0, 4, 5, 6}) rest -= GetColSize(col);
    if (rest < 100 || rest == GetColSize(1)) return;
    SetColSize(1, rest);
    ForceRefresh();
  }

  /** std::sort support: Compare two ConnectionParams w r t state. */
  class ConnStateCompare {
  public:
    explicit ConnStateCompare(Connections* connections)
        : m_conns(connections) {}
    bool operator()(const ConnectionParams* p1,
                    const ConnectionParams* p2) const {
      int row1 = m_conns->FindConnectionIndex(p1);
      int row2 = m_conns->FindConnectionIndex(p2);
      if (row1 == -1 && row2 == -1) return false;
      if (row1 == -1) return false;
      if (row2 == -1) return true;
      const int v1 = m_conns->GetCellValue(row1, 4)[0];
      const int v2 = m_conns->GetCellValue(row2, 4)[0];
      return v1 < v2;
    }
    Connections* m_conns;
  };

  /**
   * Find index in m_connections for given pointer.
   * @return positive index if found, else -1;
   */
  int FindConnectionIndex(const ConnectionParams* cp) const {
    using namespace std;
    auto key = cp->GetKey();
    auto found = find_if(
        m_connections.begin(), m_connections.end(),
        [key](const ConnectionParams* cp) { return cp->GetKey() == key; });
    if (found == m_connections.end()) return -1;
    return static_cast<int>(found - m_connections.begin());
  }

private:
  /**
   *  Return pointer to parameters related to row.
   *  @return valid pointer if found, else nullptr.
   */
  ConnectionParams* FindRowConnection(const int row) const {
    auto found = find_if(m_connections.begin(), m_connections.end(),
                         [&](const ConnectionParams* p) {
                           return GetCellValue(row, 7) == p->GetKey();
                         });
    return found != m_connections.end() ? *found : nullptr;
  }

  /**
   *  Ensure that grid and tooltips has allocated at least given amount of
   *  rows.
   */
  void EnsureRows(size_t rows) {
    for (unsigned i = m_tooltips.size(); i <= rows; i++)
      m_tooltips.emplace_back(7);
    for (unsigned i = GetNumberRows(); i <= rows; i++) AppendRows(1, false);
  }

  /** Set up column attributes: alignment, font size, read-only, etc. */
  void SetColAttributes(const wxWindow* parent) {
    if (IsWindows()) {
      // Set all cells to global color scheme
      SetDefaultCellBackgroundColour(GetGlobalColor("DILG1"));
    }
    auto enable_attr = new wxGridCellAttr();
    enable_attr->SetAlignment(wxALIGN_CENTRE, wxALIGN_CENTRE);

#ifdef __OCPN__IOS__
    // iOS: a switch; OnClickCell() toggles it, the cell is read-only so its
    // editor does not open. The columns are not auto-sized, so make room for
    // it.
    enable_attr->SetRenderer(ocpnios_NewSwitchCellRenderer());
    enable_attr->SetReadOnly(true);
    SetColSize(0, wxMax(GetColSize(0), 8 * wxWindow::GetCharWidth()));
#else
    if (IsAndroid())
      enable_attr->SetRenderer(
          new BitmapEnableCellRenderer(wxWindow::GetCharWidth() * 3 / 2, m_cs));
    else
      enable_attr->SetRenderer(new wxGridCellBoolRenderer());
#endif

    enable_attr->SetEditor(new wxGridCellBoolEditor());
    if (IsWindows()) enable_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(0, enable_attr);

    auto protocol_attr = new wxGridCellAttr();
    protocol_attr->SetAlignment(wxALIGN_LEFT, wxALIGN_CENTRE);
    protocol_attr->SetReadOnly(true);
#ifdef __OCPN__IOS__
    protocol_attr->SetRenderer(ocpnios_NewConnectionTextRenderer());
#endif
    if (IsWindows())
      protocol_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(1, protocol_attr);

    auto in_out_attr = new wxGridCellAttr();
    in_out_attr->SetAlignment(wxALIGN_CENTRE, wxALIGN_CENTRE);
    in_out_attr->SetReadOnly(true);
    if (IsWindows()) in_out_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(2, in_out_attr);

    auto port_attr = new wxGridCellAttr();
    port_attr->SetAlignment(wxALIGN_LEFT, wxALIGN_CENTRE);
    port_attr->SetReadOnly(true);
    if (IsWindows()) port_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(3, port_attr);

    auto status_attr = new wxGridCellAttr();
    status_attr->SetAlignment(wxALIGN_CENTRE, wxALIGN_CENTRE);
    status_attr->SetReadOnly(true);
    status_attr->SetFont(parent->GetFont().Scale(1.3));
    if (IsWindows()) status_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(4, status_attr);

    auto edit_attr = new wxGridCellAttr();
    edit_attr->SetAlignment(wxALIGN_CENTRE, wxALIGN_CENTRE);
    edit_attr->SetFont(parent->GetFont().Scale(1.3));
    edit_attr->SetReadOnly(true);
    if (IsWindows()) edit_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(5, edit_attr);

    auto delete_attr = new wxGridCellAttr();
    delete_attr->SetAlignment(wxALIGN_LEFT, wxALIGN_CENTRE);
    delete_attr->SetFont(parent->GetFont().Scale(1.3));
    delete_attr->SetTextColour(*wxRED);
    delete_attr->SetReadOnly(true);
    if (IsWindows()) delete_attr->SetBackgroundColour(GetGlobalColor("DILG1"));
    SetColAttr(6, delete_attr);
  }

  /** User mouse click on grid dispatcher. */
  void OnClickCell(int row, int col) {
    if (col == 0)
      HandleEnable(row);
    else if (col == 5) {
      HandleEdit(row);
#ifdef __OCPN__IOS__
    } else if (col == 1) {
      HandleEdit(row);
#endif
    } else if (col == 6) {
      HandleDelete(row);
    }
  }

  /** Handle mouse movements i.e., the tooltips. */
  void OnMouseMove(wxMouseEvent& ev) {
    if (!IsShown()) return;
    const wxPoint pt = ev.GetPosition();
    int row = YToRow(pt.y);
    int col = XToCol(pt.x);
    if (col < 0 || col >= 7 || row < 0 || row >= GetNumberRows()) return;
    if (row * 7 + col == m_last_tooltip_cell) return;
    m_last_tooltip_cell = row * 7 + col;
    GetGridWindow()->SetToolTip(m_tooltips[row][col]);
    ev.Skip();
  }

  /** Handle connections driver statistics status changes event. */
  void OnConnectionChange(const std::vector<ConnectionParams*>& connections) {
    bool refresh_needed = false;
    for (auto it = connections.begin(); it != connections.end(); ++it) {
      ConnState state = m_conn_states.GetDriverState(
          (*it)->GetCommProtocol(), (*it)->GetStrippedDSPort());
      if (!(*it)->is_enabled) state = ConnState::Disabled;
      auto row = static_cast<int>(it - connections.begin());
      EnsureRows(row);
      switch (state) {
        case ConnState::Disabled:
          SetCellValue(row, 4, UtfFilledCircle());
          m_tooltips[row][4] = _("Disabled");
          refresh_needed = true;
          break;
        case ConnState::NoStats:
          SetCellValue(row, 4, UtfOpenCircle());
          m_tooltips[row][4] = _("No driver statistics available");
          refresh_needed = true;
          break;
        case ConnState::NoData:
          SetCellValue(row, 4, "!");
          m_tooltips[row][4] = _("No data flowing through connection");
          refresh_needed = true;
          break;
        case ConnState::Unavailable:
          SetCellValue(row, 4, "X");
          m_tooltips[row][4] = _("The device is unavailable");
          refresh_needed = true;
          break;
        case ConnState::Ok:
          SetCellValue(row, 4, UtfCheckMark());
          m_tooltips[row][4] = _("Data is flowing");
          refresh_needed = true;
          break;
      }
#ifdef __OCPN__IOS__
      // iOS: a word instead of a symbol; column 1 shows it.
      SetCellValue(row, 4, ocpnios_ConnStateWord(state));
#endif
    }
    if (refresh_needed) ForceRefresh();
  }

  /** HandleSort() helper: change column used to sort. */
  void SetSortingColumn(int col) {
    if (GetSortingColumn() != wxNOT_FOUND) {
      int old_col = GetSortingColumn();
      auto label = GetColLabelValue(old_col);
      if (label[0] == UtfArrowDown()[0])
        SetColLabelValue(old_col, label.substr(2));
    }
    auto label = GetColLabelValue(col);
    if (label[0] != UtfArrowDown()[0])
      SetColLabelValue(col, UtfArrowDown() + " " + label);
    wxGrid::SetSortingColumn(col);
    Fit();
  }

  /** Handle user click on column header */
  void HandleSort(int col) {
    if (col > 4) return;
    auto& params = TheConnectionParams();
    if (col < 4)
      std::sort(params.begin(), params.end(), ConnCompare(col));
    else  // col == 4
      std::sort(params.begin(), params.end(), ConnStateCompare(this));
    ReloadGrid(TheConnectionParams());
    SetSortingColumn(col);
  }

  /** Handle user click on the enable/disable checkbox. */
  void HandleEnable(int row) {
    ConnectionParams* cp = FindRowConnection(row);
    if (!cp) return;
    cp->is_enabled = !cp->is_enabled;
    cp->is_setup = FALSE;  // trigger a rebuild/takedown of the connection
    SetCellValue(row, 0, cp->is_enabled ? "1" : "");
    if (cp->is_enabled)
      m_tooltips[row][0] = _("Enabled, click to disable");
    else
      m_tooltips[row][0] = _("Disabled, click to enable");
    DriverStats stats;
    stats.driver_iface = cp->GetStrippedDSPort();
    stats.driver_bus = cp->GetCommProtocol();
    m_conn_states.HandleDriverStats(stats);
    StopAndRemoveCommDriver(cp->GetStrippedDSPort(), cp->GetCommProtocol());
    if (cp->is_enabled) MakeCommDriver(cp);
    cp->is_setup = true;
    if (!cp->is_enabled) {
      SetCellValue(row, 4, UtfFilledCircle());
      // ForceRefresh() apparently broken, see #4648
      ReloadGrid(TheConnectionParams());
    }
  }

  /** Handle user click on Edit gear symbol. */
  void HandleEdit(int row) {
    if (ConnectionParams* cp = FindRowConnection(row)) {
      Show(GetNumberRows() > 0);
      m_on_edit_conn(cp, true);
    }
  }

  /** Handle user click on Delete trash bin symbol. */
  void HandleDelete(int row) {
    ConnectionParams* cp = FindRowConnection(row);
    auto found = std::find(m_connections.begin(), m_connections.end(), cp);
    if (found != m_connections.end()) {
      std::stringstream ss;
      ss << _("Ok to delete connection on ") << (*found)->GetStrippedDSPort();
      int rcode = OCPNMessageBox(this, ss.str(), _("Delete connection?"),
                                 wxOK | wxCANCEL);
      if (rcode != wxID_OK && rcode != wxID_YES) return;
      delete (*found)->options_panel;
      StopAndRemoveCommDriver((*found)->GetStrippedDSPort(),
                              (*found)->GetCommProtocol());
      TheConnectionParams().erase(found);
      if (GetNumberRows() > static_cast<int>(m_connections.size()))
        DeleteRows(GetNumberRows() - 1);
      m_on_conn_delete.Notify();
    }
  }

  obs::Listener conn_change_lstnr;
  std::vector<std::vector<std::string>> m_tooltips;
  ConnStates m_conn_states;
  const std::vector<ConnectionParams*>& m_connections;
  std::array<unsigned, 7> m_header_column_widths;
  int m_last_tooltip_cell;
  ColorScheme m_cs;
  obs::EventVar& m_on_conn_delete;
  std::function<void(ConnectionParams* p, bool editing)> m_on_edit_conn;
};

/** Indeed: the General  panel. */
class GeneralPanel : public wxPanel {
public:
  explicit GeneralPanel(wxWindow* parent) : wxPanel(parent, wxID_ANY) {
    auto sizer = new wxStaticBoxSizer(wxVERTICAL, this, _("General"));
    SetSizer(sizer);
    auto flags = wxSizerFlags().Border();
    m_upload_options = new UploadOptionsChoice(this);
    sizer->Add(m_upload_options, flags);
    sizer->Add(new PrioritiesBtn(this), flags);
  }

  void SetColorScheme(ColorScheme) {
    DimeControl(m_upload_options);
    Refresh();
  }

private:
  /** Button invokes "Adjust communication priorities" GUI. */
  class PrioritiesBtn final : public wxButton {
  public:
    explicit PrioritiesBtn(wxWindow* parent)
        : wxButton(parent, wxID_ANY, _("Adjust Nav data priorities...")),
          m_priority_dlg(new PriorityDlg(parent)) {
      m_priority_dlg->Hide();
      Bind(wxEVT_COMMAND_BUTTON_CLICKED,
           [&](wxCommandEvent&) { m_priority_dlg->Show(); });
    }

  private:
    PriorityDlg* m_priority_dlg;
  };

  /** The select Generic, Garmin or Furuno upload options choice */
  class UploadOptionsChoice final : public wxRadioBox, public ApplyCancel {
  public:
    explicit UploadOptionsChoice(wxWindow* parent) : wxRadioBox() {
      wxArrayString wx_choices;
      for (auto& c : choices) wx_choices.Add(c);
      Create(parent, wxID_ANY, _("Upload Format"), wxDefaultPosition,
             wxDefaultSize, wx_choices, 0, wxRA_SPECIFY_ROWS);
      DimeControl(this);
      UploadOptionsChoice::Cancel();
    }

    void Cancel() override {
      if (g_bGarminHostUpload)
        SetSelection(1);
      else if (g_GPS_Ident == "FurunoGP3X")
        SetSelection(2);
      else
        SetSelection(0);
    }

    void Apply() override {
      switch (GetSelection()) {
        case 0:
          g_bGarminHostUpload = false;
          g_GPS_Ident = "Generic";
          break;
        case 1:
          g_bGarminHostUpload = true;
          g_GPS_Ident = "Generic";
          break;
        case 2:
          g_bGarminHostUpload = false;
          g_GPS_Ident = "FurunoGP3X";
          break;
        default:
          assert(false && "Invalid upload case option");
      }
    }

    const std::array<wxString, 3> choices = {
        _("Generic NMEA 0183"), _("Garmin Host mode"), _("Furuno GP4X")};
  };

  UploadOptionsChoice* m_upload_options;
};

/** Indeed: The "Advanced" panel. */
class AdvancedPanel : public wxPanel {
public:
  explicit AdvancedPanel(wxWindow* parent) : wxPanel(parent, wxID_ANY) {
    auto sizer = new wxStaticBoxSizer(wxVERTICAL, this, "");
    sizer->Add(new BearingsCheckbox(this), wxSizerFlags().Expand());
    sizer->Add(new ExtraRmbRmcLine(this), wxSizerFlags().Expand());
    sizer->Add(new NmeaFilterRow(this), wxSizerFlags().Expand());
    sizer->Add(new TalkerIdRow(this), wxSizerFlags().Expand());
    sizer->Add(new NetmaskRow(this), wxSizerFlags().Expand());
    SetSizer(sizer);
  }

private:
  /** "Use magnetic bearing..." checkbox bound to g_bMagneticAPB. */
  class BearingsCheckbox : public wxCheckBox, public ApplyCancel {
  public:
    explicit BearingsCheckbox(wxWindow* parent)
        : wxCheckBox(parent, wxID_ANY,
                     _("Use magnetic bearing in output sentence APB")) {
      wxCheckBox::SetValue(g_bMagneticAPB);
    }

    void Apply() override { g_bMagneticAPB = GetValue(); }
    void Cancel() override { SetValue(g_bMagneticAPB); }
  };

  class ExtraRmbRmcLine : public wxPanel {
    class RmbRmcCheckbox : public wxCheckBox, public ApplyCancel {
    public:
      explicit RmbRmcCheckbox(wxWindow* parent)
          : wxCheckBox(parent, wxID_ANY,
                       _("Always send RMB and RMC NMEA0183 data")) {
        wxCheckBox::SetValue(g_always_send_rmb_rmc);
      }

      void Apply() override { g_always_send_rmb_rmc = GetValue(); }
      void Cancel() override { SetValue(g_always_send_rmb_rmc); }
    };

  public:
    explicit ExtraRmbRmcLine(wxWindow* parent) : wxPanel(parent, wxID_ANY) {
      auto hbox = new wxBoxSizer(wxHORIZONTAL);
      hbox->Add(new RmbRmcCheckbox(this), wxSizerFlags().Expand());
      hbox->Add(1, 1, 1, wxEXPAND);
      hbox->Add(new InfoButton(this, g_btouch, kInfoHeader, kInfo),
                wxSizerFlags().Border());
      SetSizer(hbox);
      wxWindow::Layout();
      wxWindow::Show();
    }
  };

  /** NMEA filter setup bound to g_bfilter_cogsog and g_COGFilterSec. */
  class NmeaFilterRow : public wxPanel, public ApplyCancel {
    wxCheckBox* checkbox;
    wxTextCtrl* filter_period;

  public:
    explicit NmeaFilterRow(wxWindow* parent) : wxPanel(parent) {
      auto hbox = new wxBoxSizer(wxHORIZONTAL);
      checkbox = new wxCheckBox(
          this, wxID_ANY,
          _("Filter NMEA course and speed data. Filter period: "));
      checkbox->SetValue(g_bfilter_cogsog);
      hbox->Add(checkbox, wxSizerFlags().Align(wxALIGN_CENTRE));
      filter_period =
          new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition,
                         wxSize(50, 3 * wxWindow::GetCharWidth()), 0);
      filter_period->SetValue(std::to_string(g_COGFilterSec));
      hbox->Add(filter_period, wxSizerFlags().Border());
      SetSizer(hbox);
      NmeaFilterRow::Cancel();
    }

    void Apply() override {
      std::stringstream ss;
      ss << filter_period->GetValue();
      ss >> g_COGFilterSec;
      g_bfilter_cogsog = checkbox->GetValue();
    }

    void Cancel() override {
      std::stringstream ss;
      ss << g_COGFilterSec;
      filter_period->SetValue(ss.str());
      checkbox->SetValue(g_bfilter_cogsog);
    }
  };

  /** NMEA Talker ID configuration, bound to g_TalkerIdText. */
  class TalkerIdRow : public wxPanel, public ApplyCancel {
    wxTextCtrl* text_ctrl;

  public:
    explicit TalkerIdRow(wxWindow* parent) : wxPanel(parent) {
      auto hbox = new wxBoxSizer(wxHORIZONTAL);
      hbox->Add(new wxStaticText(this, wxID_ANY, _("NMEA 0183 Talker Id: ")),
                wxSizerFlags().Align(wxALIGN_CENTRE_VERTICAL).Border());
      text_ctrl = new wxTextCtrl(
          this, wxID_ANY, "", wxDefaultPosition,
          wxSize(4 * wxWindow::GetCharWidth(), 3 * wxWindow::GetCharWidth()));
      text_ctrl->SetToolTip(
          _("Enter a two-letter talker ID to override the default ID in NMEA "
            "sentences generated by OpenCPN (e.g., GP, HC, EC). This affects "
            "only sentences created by OpenCPN, not those forwarded from other "
            "devices."));
      text_ctrl->SetValue(g_TalkerIdText);
      hbox->Add(text_ctrl, wxSizerFlags().Border());
      SetSizer(hbox);
      TalkerIdRow::Cancel();
    }

    void Apply() override { g_TalkerIdText = text_ctrl->GetValue(); }
    void Cancel() override { text_ctrl->SetValue(g_TalkerIdText); }
  };

  /** Global netmask configuration bound to g_netmask_bits. */
  class NetmaskRow : public wxPanel, public ApplyCancel {
  public:
    explicit NetmaskRow(wxWindow* parent)
        : wxPanel(parent),
          m_spin_ctrl(new wxSpinCtrl(this, wxID_ANY)),
          m_text(new wxStaticText(this, wxID_ANY, "")) {
      m_spin_ctrl->SetRange(8, 32);
      auto hbox = new wxBoxSizer(wxHORIZONTAL);
      auto flags = wxSizerFlags().Align(wxALIGN_CENTRE_VERTICAL).Border();
      hbox->Add(new wxStaticText(this, wxID_ANY, _("Netmask: ")), flags);
      hbox->Add(m_text, flags);
      hbox->Add(new wxStaticText(this, wxID_ANY, _("length (bits): ")), flags);
      hbox->Add(m_spin_ctrl, flags);
      SetSizer(hbox);
      NetmaskRow::Cancel();

      Bind(wxEVT_SPINCTRL, [&](wxSpinEvent&) {
        m_text->SetLabel(BitsToDottedMask(m_spin_ctrl->GetValue()));
        Layout();
      });
    }

    void Apply() override { g_netmask_bits = m_spin_ctrl->GetValue(); }

    void Cancel() override {
      m_spin_ctrl->SetValue(g_netmask_bits);
      m_text->SetLabel(BitsToDottedMask(m_spin_ctrl->GetValue()));
      Layout();
    }

  private:
    wxSpinCtrl* m_spin_ctrl;
    wxStaticText* m_text;
  };
};

/** Top panel: connections grid, "Add new connection", general options. */
class TopPanel : public wxPanel {
public:
  TopPanel(wxWindow* parent, const std::vector<ConnectionParams*>& connections,
           obs::EventVar& evt_add_connection,
           const std::function<void(ConnectionParams* p, bool editing)>&
               on_edit_conn)
      : wxPanel(parent, wxID_ANY),
        m_evt_add_connection(evt_add_connection),
        m_connections(connections) {
    auto vbox = new wxBoxSizer(wxVERTICAL);
    auto conn_grid = new Connections(this, m_connections, m_evt_add_connection,
                                     on_edit_conn);
    vbox->AddSpacer(wxWindow::GetCharHeight());
    auto conn_flags = wxSizerFlags().Border();
    if (IsAndroid()) {
      conn_flags = wxSizerFlags().Border().Expand();
    } else if (IsIos()) {
      // The full width, and no space above the row to add a connection.
      conn_flags = wxSizerFlags().Border(wxLEFT | wxRIGHT | wxTOP).Expand();
    }
    vbox->Add(conn_grid, conn_flags);
    auto add_button =
        new AddConnectionButton(this, m_evt_add_connection, on_edit_conn);
#ifdef __OCPN__IOS__
    // iOS: a row under the list, not a button.
    ocpnios_RowButtonLook(add_button);
    ocpnios_CardLook(conn_grid, add_button);
    vbox->Add(add_button,
              wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM).Expand());
    // iOS: there is no menu bar, so the Data Monitor opens from a row of its
    // own under the list.
    auto monitor_button = new wxButton(this, wxID_ANY, _("Data Monitor"));
    monitor_button->Bind(wxEVT_BUTTON, [](wxCommandEvent&) {
      wxWindow* monitor = wxWindow::FindWindowByName(kDataMonitorWindowName);
      if (monitor) {
        monitor->Show();
        monitor->Raise();
      }
    });
    ocpnios_NavRowLook(monitor_button);
    vbox->AddSpacer(wxWindow::GetCharHeight());
    vbox->Add(monitor_button,
              wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM).Expand());
#else
    vbox->Add(add_button, wxSizerFlags().Border());
#endif
    vbox->Add(0, wxWindow::GetCharHeight());  // Expanding spacer
    auto panel_flags =
        wxSizerFlags().Border(wxLEFT | wxDOWN | wxRIGHT).Expand();
    m_general_panel = new GeneralPanel(this);
    m_general_panel->SetMinSize(m_general_panel->GetBestSize());
    vbox->Add(m_general_panel, panel_flags);

    auto advanced_panel = new AdvancedPanel(this);
    m_advanced_panel = advanced_panel;
    auto adv_box = new wxBoxSizer(wxHORIZONTAL);
    adv_box->Add(new wxStaticText(this, wxID_ANY, _("Advanced")));
    auto on_advanced_click = [&] {
      Layout();
      if (!GetParent()) return;
      GetParent()->Layout();
      if (auto w = conn_edit::FindParentOfType<wxScrolled<wxPanel>>(this))
        w->FitInside();
    };
    adv_box->Add(new ExpandablePanel(this, advanced_panel, on_advanced_click));
    vbox->Add(adv_box, wxSizerFlags().Border());
    vbox->Add(advanced_panel, wxSizerFlags().Border());

    SetSizer(vbox);
    wxWindowBase::Layout();
    wxWindow::Show();

    auto on_evt_update_connections = [&, conn_grid](ObservedEvt&) {
      conn_grid->ReloadGrid(TheConnectionParams());
      conn_grid->Show(conn_grid->GetNumberRows() > 0);
      Layout();
      FitInside();
    };
    m_add_connection_lstnr.Init(m_evt_add_connection,
                                on_evt_update_connections);
    m_conn_grid = conn_grid;
  }

  void SetColorScheme(const ColorScheme cs) const {
    m_conn_grid->SetColorScheme(cs);
    m_general_panel->SetColorScheme(cs);
  }
  [[nodiscard]] Connections* GetConnectionsGrid() const { return m_conn_grid; }

  obs::EventVar& m_evt_add_connection;

private:
  const std::vector<ConnectionParams*>& m_connections;
  obs::Listener m_add_connection_lstnr;
  Connections* m_conn_grid;
  GeneralPanel* m_general_panel;
  AdvancedPanel* m_advanced_panel;
};

/** Top window. */
class EditPanel : public wxScrolled<wxPanel> {
public:
  EditPanel(wxWindow* parent, const std::vector<ConnectionParams*>& connections,
            obs::EventVar& evt_add_connection)
      : wxScrolled<wxPanel>(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                            wxVSCROLL | wxHSCROLL),
        m_edited_connection(nullptr),
        m_edit_panel(nullptr) {
    auto vbox = new wxBoxSizer(wxVERTICAL);
    SetSizer(vbox);

    auto on_edit_connection = [&](ConnectionParams* p, bool editing) {
      if (editing)
        HandleEdit(p);
      else
        HandleNew(p);
    };

    m_top_panel =
        new TopPanel(this, connections, evt_add_connection, on_edit_connection);
    vbox->Add(m_top_panel, wxSizerFlags(1).Expand());
    auto on_cancel = [&] { SwitchToGrid(); };

    auto on_edit_click = [&](std::unique_ptr<ConnectionParams> params,
                             bool new_mode) {
      HandleEditFinish(params, new_mode);
    };

    m_edit_panel =
        AbstractConnectionEditDlg::Create(this, on_cancel, on_edit_click);
    vbox->Add(m_edit_panel, wxSizerFlags(1).Expand());
    wxScrolled<wxPanel>::Layout();
    m_edit_panel->Hide();

    if (IsAndroid())
      SetScrollRate(1, 1);
    else
      SetScrollRate(10, 10);
  }

  void SetColorScheme(ColorScheme cs) const {
    if (m_top_panel) m_top_panel->SetColorScheme(cs);
  }

  void HandleEdit(ConnectionParams* p) {
    m_edited_connection = p;
    m_edit_panel->SetParams(std::make_unique<ConnectionParams>(*p));
    SwitchToEditor();
  }

  void HandleNew(ConnectionParams*) {
    m_edit_panel->SetParams(nullptr);
    SwitchToEditor();
  }

  void SwitchToEditor() {
    ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_NEVER);
    Scroll(0, 0);
    m_top_panel->Hide();  // TopPanel
    m_edit_panel->EnableScroll(true);
    DimeControl(m_edit_panel);
    m_edit_panel->Reload();
    m_edit_panel->Show();
    g_options->ShowOKButtons(false);
    g_options->Layout();
  }

  void SwitchToGrid() {
    m_edit_panel->Hide();
    m_edit_panel->EnableScroll(false);
    m_top_panel->GetConnectionsGrid()->ReloadGrid(TheConnectionParams());
    m_top_panel->Show();
    g_options->ShowOKButtons(true);
    g_options->Layout();
    FitInside();
    Scroll(0, 0);
    ShowScrollbars(wxSHOW_SB_DEFAULT, wxSHOW_SB_DEFAULT);
    if (auto parent = GetParent()) parent->Layout();
  }

  void HandleEditFinish(const std::unique_ptr<ConnectionParams>& new_params,
                        bool new_mode) {
    if (!new_mode) {
      // OK from EDIT mode
      StopAndRemoveCommDriver(m_edited_connection->GetStrippedDSPort(),
                              m_edited_connection->GetCommProtocol());
      assert(m_edited_connection && "No edited connection");
      int index = m_top_panel->GetConnectionsGrid()->FindConnectionIndex(
          m_edited_connection);
      assert(index != -1 && "Cannot look up connection index");
      *TheConnectionParams()[index] = *new_params;
      TheConnectionParams()[index]->is_setup = false;  // Trigger new stream
      m_edited_connection = nullptr;
    } else {
      //  OK from NEW mode
      ConnectionParams cp = m_edit_panel->GetEditedParams();
      if (FindConnectionByIface(&cp)) {
        wxMessageDialog dialog(this, kInterfaceExistsMessage,
                               _("Driver creation warning"),
                               wxOK | wxCENTRE | wxICON_WARNING);
        dialog.ShowModal();
      }
      if (cp.IsPortValid()) {
        // Trigger new stream
        cp.is_setup = false;
        // transfer ownership FIXME use smart pointers
        auto new_cp = new ConnectionParams(cp);
        TheConnectionParams().push_back(new_cp);
      } else {
        wxString msg =
            _("Unable to create a connection as configured. "
              "Connected port or address was missing.");
        auto& noteman = NotificationManager::GetInstance();
        noteman.AddNotification(NotificationSeverity::kWarning,
                                msg.ToStdString(), 60);
      }
      UpdateDatastreams();
      m_top_panel->m_evt_add_connection.Notify();
    }

    SwitchToGrid();
    UpdateDatastreams();
  }

private:
  const ConnectionParams* m_edited_connection;
  AbstractConnectionEditDlg* m_edit_panel;
  TopPanel* m_top_panel;
};

}  // anonymous namespace

/** Main window: Panel with a single TopScroll child. */
ConnectionsDlg::ConnectionsDlg(
    wxWindow* parent, const std::vector<ConnectionParams*>& connections)
    : wxPanel(parent, wxID_ANY), m_connections(connections) {
  const auto vbox = new wxBoxSizer(wxVERTICAL);
  vbox->Add(new EditPanel(this, connections, m_evt_add_connection),
            wxSizerFlags(1).Expand());
  SetSizer(vbox);
  wxWindow::Layout();
  wxWindow::Show();
}

void ConnectionsDlg::DoApply(wxWindow* root) {
  for (wxWindow* child : root->GetChildren()) {
    if (auto widget = dynamic_cast<ApplyCancel*>(child)) widget->Apply();
    DoApply(child);
  }
}

void ConnectionsDlg::DoCancel(wxWindow* root) {
  for (wxWindow* child : root->GetChildren()) {
    if (auto widget = dynamic_cast<ApplyCancel*>(child)) widget->Cancel();
    DoCancel(child);
  }
}

void ConnectionsDlg::ApplySettings() { DoApply(this); }

void ConnectionsDlg::CancelSettings() { DoCancel(this); }

void ConnectionsDlg::SetColorScheme(ColorScheme cs) {
  auto w = dynamic_cast<EditPanel*>(FindWindowByName(TopScrollWindowName));
  if (w) w->SetColorScheme(cs);
}
