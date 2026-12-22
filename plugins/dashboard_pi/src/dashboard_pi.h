/**************************************************************************
 *   Copyright (C) 2010 by Jean-Eudes Onfray                               *
 *   Copyright (C) 2010 by David S. Register                               *
 *   Copyright (C) 2023 by Bernd Cirotzki   --  special color design       *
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
 * Dashboard plugin
 */

#ifndef DASHBOARDPI_H_
#define DASHBOARDPI_H_

#include <wx/wxprec.h>

#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/aui/aui.h>
#include <wx/clrpicker.h>
#include <wx/fileconf.h>
#include <wx/fontpicker.h>
#include "ocpn-nlohmann/json.hpp"
#include <wx/listctrl.h>
#include <wx/notebook.h>
#include <wx/spinctrl.h>
#include <wx/statline.h>

#ifdef __ANDROID__
#include <wx/qt/private/wxQtGesture.h>
#endif

#include "iir_filter.h"
#include "instrument.h"
#include "nmea0183/nmea0183.h"
#include "ocpn_plugin.h"
#include "rudder_angle.h"
#include "speedometer.h"
#include "wind.h"
#include "wind_history.h"

#ifndef PI
#define PI 3.1415926535897931160E0 /* pi */
#endif

#define PLUGIN_VERSION_MAJOR 1
#define PLUGIN_VERSION_MINOR 2

#define MY_API_VERSION_MAJOR 1
#define MY_API_VERSION_MINOR 8

// Request default positioning of toolbar tool
#define DASHBOARD_TOOL_POSITION -1

// Set watchdog to comply with OCPN WD.
#define gps_watchdog_timeout_ticks GetGlobalWatchdogTimoutSeconds()

// SignalK motor & environ instr defaults 30 sec update frequency
#define no_nav_watchdog_timeout_ticks 40
#define GEODESIC_RAD2DEG(r) ((r) * (180.0 / M_PI))
#define MS2KNOTS(r) ((r) * (1.9438444924406))
#define KELVIN2C(r) ((r) - (273.15))
#define PA2HPA(r) ((r) / (100))
#define METERS2NM(r) ((r) / (1852))

#define wxFontPickerCtrl OCPNFontButton

class DashboardWindow;
class DashboardWindowContainer;
class DashboardInstrumentContainer;
class OCPNFontButton;

WX_DEFINE_ARRAY(InstrumentProperties *, wxArrayOfInstrumentProperties);

class EditDialog : public wxDialog {
private:
protected:
  wxStaticText *m_staticText1;
  wxStaticText *m_staticText5;
  wxStaticText *m_staticText2;
  wxStaticText *m_staticText6;
  wxStaticText *m_staticText3;
  wxStaticText *m_staticText4;
  wxStaticLine *m_staticline1;
  wxStaticLine *m_staticline2;
  wxStaticText *m_staticText7;
  wxStaticText *m_staticText9;
  wxStaticText *m_staticText10;
  wxStdDialogButtonSizer *m_sdbSizer3;
  wxButton *m_sdbSizer3OK;
  wxButton *m_sdbSizer3Cancel;

  // Virtual event handlers, override them in your derived class
  virtual void OnSetdefault(wxCommandEvent &event);

public:
  wxFontPickerCtrl *m_fontPicker2;
  wxColourPickerCtrl *m_colourPicker1;
  wxFontPickerCtrl *m_fontPicker4;
  wxColourPickerCtrl *m_colourPicker2;
  wxFontPickerCtrl *m_fontPicker5;
  wxFontPickerCtrl *m_fontPicker6;
  wxColourPickerCtrl *m_colourPicker3;
  wxColourPickerCtrl *m_colourPicker4;
  wxButton *m_button1;

  EditDialog(wxWindow *parent, InstrumentProperties &Properties,
             wxWindowID id = wxID_ANY,
             const wxString &title = "Edit Instrument",
             const wxPoint &pos = wxDefaultPosition,
             const wxSize &size = wxSize(-1, -1),
             long style = wxDEFAULT_DIALOG_STYLE);

  ~EditDialog() override;
};

class DashboardWindowContainer {
public:
  DashboardWindowContainer(DashboardWindow *dashboard_window, wxString name,
                           wxString caption, wxString orientation,
                           wxArrayInt inst,
                           wxArrayOfInstrumentProperties inProberty) {
    m_pDashboardWindow = dashboard_window;
    m_sName = name;
    m_sCaption = caption;
    m_sOrientation = orientation;
    m_aInstrumentList = inst;
    m_aInstrumentPropertyList = inProberty;
    m_bIsVisible = false;
    m_bIsDeleted = false;
  }

  ~DashboardWindowContainer() {
    for (unsigned int i = 0; i < m_aInstrumentPropertyList.GetCount(); i++) {
      InstrumentProperties *Inst = m_aInstrumentPropertyList.Item(i);
      delete Inst;
    }
  }
  DashboardWindow *m_pDashboardWindow;
  bool m_bIsVisible;
  bool m_bIsDeleted;
  bool m_bPersVisible;  // Persists visibility, even when Dashboard tool is
                        // toggled off.
  wxString m_sName;
  wxString m_sCaption;
  wxString m_sOrientation;
  wxArrayInt m_aInstrumentList;
  wxArrayOfInstrumentProperties m_aInstrumentPropertyList;
  wxSize m_best_size;
  wxSize m_conf_best_size;
  wxSize m_persist_size;
};

class DashboardInstrumentContainer {
public:
  DashboardInstrumentContainer(int id, DashboardInstrument *instrument,
                               CapType capa) {
    m_ID = id;
    m_pInstrument = instrument;
    m_cap_flag = capa;
  }
  ~DashboardInstrumentContainer() { delete m_pInstrument; }

  DashboardInstrument *m_pInstrument;
  int m_ID;
  CapType m_cap_flag;
};

//    Dynamic arrays of pointers need explicit macros in wx261
#ifdef __WX261
WX_DEFINE_ARRAY_PTR(DashboardWindowContainer *, wxArrayOfDashboard);
WX_DEFINE_ARRAY_PTR(DashboardInstrumentContainer *, wxArrayOfInstrument);
#else
WX_DEFINE_ARRAY(DashboardWindowContainer *, wxArrayOfDashboard);
WX_DEFINE_ARRAY(DashboardInstrumentContainer *, wxArrayOfInstrument);
#endif

//----------------------------------------------------------------------------------------------------------
//    The PlugIn Class Definition
//----------------------------------------------------------------------------------------------------------

class dashboard_pi : public wxTimer, opencpn_plugin_18 {
public:
  dashboard_pi(void *ppimgr);
  ~dashboard_pi() override;

  //    The required PlugIn Methods
  int Init() override;  // Hides wxTimer::Init()...
  bool DeInit() override;

  void Notify() override;

  int GetAPIVersionMajor() override;
  int GetAPIVersionMinor() override;
  int GetPlugInVersionMajor() override;
  int GetPlugInVersionMinor() override;
  wxBitmap *GetPlugInBitmap() override;
  wxString GetCommonName() override;
  wxString GetShortDescription() override;
  wxString GetLongDescription() override;

  //    The optional method overrides
  void SetNMEASentence(wxString &sentence) override;
  void SetPositionFixEx(PlugIn_Position_Fix_Ex &pfix) override;
  void SetCursorLatLon(double lat, double lon) override;
  int GetToolbarToolCount() override;
  void OnToolbarToolCallback(int id) override;
  void ShowPreferencesDialog(wxWindow *parent) override;
  void SetColorScheme(PI_ColorScheme cs) override;
  void OnPaneClose(wxAuiManagerEvent &event);
  void UpdateAuiStatus() override;
  bool SaveConfig();
  void PopulateContextMenu(wxMenu *menu);
  void ShowDashboard(size_t id, bool visible);
  [[nodiscard]] int GetToolbarItemId() const { return m_toolbar_item_id; }
  int GetDashboardWindowShownCount();
  void SetPluginMessage(wxString &message_id, wxString &message_body) override;
  void UpdateSumLog(bool);

private:
  bool LoadConfig();
  void LoadFont(wxFont **target, const wxString &native_info);

  void ApplyConfig();
  void SendSentenceToAllInstruments(DASH_CAP st, double value,
                                    const wxString &unit);
  void SendSatInfoToAllInstruments(int cnt, int seq, const wxString &talk,
                                   SAT_INFO sats[4]);
  void SendUtcTimeToAllInstruments(wxDateTime value);

  void CalculateAndUpdateTWDS(double awsKnots, double awaDegrees);

  void ParseSignalK(wxString &msg);
  void handleSKUpdate(const nlohmann::json &update);
  void updateSKItem(const nlohmann::json &item, wxString &talker,
                    wxString &sfixtime);

  void HandleN2K_127245(ObservedEvt &ev);
  void HandleN2K_127257(ObservedEvt &ev);
  void HandleN2K_128259(ObservedEvt &ev);
  void HandleN2K_128267(ObservedEvt &ev);
  void HandleN2K_128275(ObservedEvt &ev);
  void HandleN2K_128777(ObservedEvt &ev);
  void HandleN2K_129029(ObservedEvt &ev);
  void HandleN2K_129540(ObservedEvt &ev);
  void HandleN2K_130306(ObservedEvt &ev);
  void HandleN2K_130310(ObservedEvt &ev);
  void HandleN2K_130313(ObservedEvt &ev);
  std::shared_ptr<ObservableListener> listener_127245;
  std::shared_ptr<ObservableListener> listener_127257;
  std::shared_ptr<ObservableListener> listener_128259;
  std::shared_ptr<ObservableListener> listener_128267;
  std::shared_ptr<ObservableListener> listener_128275;
  std::shared_ptr<ObservableListener> listener_128777;
  std::shared_ptr<ObservableListener> listener_129029;
  std::shared_ptr<ObservableListener> listener_129540;
  std::shared_ptr<ObservableListener> listener_130306;
  std::shared_ptr<ObservableListener> listener_130310;
  std::shared_ptr<ObservableListener> listener_130313;

  void HandleN0183_DBT(ObservedEvt &ev);
  void HandleN0183_DPT(ObservedEvt &ev);
  std::shared_ptr<ObservableListener> listener_dbt;
  std::shared_ptr<ObservableListener> listener_dpt;
  std::shared_ptr<HostApi123> m_host_api;

  std::string prio127245;
  std::string prio127257;
  std::string prio128259;
  std::string prio128267;
  std::string prio129029;
  std::string prioN2kPGNsat;
  std::string prio130306;
  std::string prioDBT;
  std::string prioDPT;

  wxString m_self;

  wxFileConfig *m_pconfig;
  wxAuiManager *m_pauimgr;
  int m_toolbar_item_id;

  wxArrayOfDashboard m_ArrayOfDashboardWindow;
  int m_show_id;
  int m_hide_id;

  NMEA0183 m_nmea0183;  // Used to parse NMEA Sentences
  short m_pri_position, m_pri_cogsog, m_pri_heading_m, m_pri_heading_t;
  short m_pri_var, m_pri_date_time, m_pri_awa, m_pri_twa, m_pri_depth;
  short m_pri_stw, m_pri_wtp, m_pri_atmp, m_pri_wdn, m_pri_sat_status;
  short m_pri_mda, m_pri_hum;
  // Prio: Pos from O, SK gnss.satellites, GGA sats in use, SK gnss
  // satellitesinView, GSV sats in view
  short m_pri_sat_used, m_pri_alt, m_pri_rsa, m_pri_pitch_roll;
  double m_var;
  // FFU
  int m_sats_in_use;
  int m_sats_in_view;
  double m_hdm;

  /**
   * The current time in UTC.
   *
   * Holds the current UTC time, which is obtained from various sources in the
   * following order of priority:
   * 1. SignalK navigation.datetime
   * 2. NMEA ZDA sentence
   * 3. NMEA RMC sentence
   * 4. GNSS (Global Navigation Satellite System)
   * 5. Local system clock
   *
   * The priority order ensures that the most accurate and reliable source is
   * used to set the UTC time.
   */
  wxDateTime m_utc_date_time;
  int m_config_version;
  wxString m_vdo_accumulator;
  int m_h_dx_watchdog;
  int m_hdt_watchdog;
  int m_sats_used_wdog;
  int m_sat_status_wdog;
  int m_pri_n2_k_talker;
  int m_var_watchdog;
  int m_mwva_watchdog;
  int m_mwvt_watchdog;
  int m_dpt_dbt_watchdog;
  int m_stw_watchdog;
  int m_wtp_watchdog;
  int m_rsa_watchdog;
  int m_vmg_watchdog;
  int m_vmgw_watchdog;
  int m_utc_watchdog;
  int m_atmp_watchdog;
  int m_wdn_watchdog;
  int m_mda_watchdog;
  int m_pitch_watchdog;
  int m_heel_watchdog;
  int m_alt_watchdog;
  int m_log_watchdog;
  int m_tr_log_watchdog;
  int m_hum_watchdog;
  int m_wcc_watchdog;

  IirFilter m_sog_filter;
  IirFilter m_cog_filter;
  IirFilter m_aws_filter;
  IirFilter m_awa_filter;

  // protected:
  //      DECLARE_EVENT_TABLE();
};

class DashboardPreferencesDialog : public wxDialog {
public:
  DashboardPreferencesDialog(wxWindow *pparent, wxWindowID id,
                             wxArrayOfDashboard config);
  ~DashboardPreferencesDialog() override = default;

  void OnCloseDialog(wxCloseEvent &event);
  void OnDashboardSelected(wxListEvent &event);
  void OnDashboardAdd(wxCommandEvent &event);
  void OnDashboardDelete(wxCommandEvent &event);
  void OnInstrumentSelected(wxListEvent &event);
  void OnInstrumentAdd(wxCommandEvent &event);
  void OnInstrumentEdit(wxCommandEvent &event);
  void OnInstrumentDelete(wxCommandEvent &event);
  void OnInstrumentUp(wxCommandEvent &event);
  void OnInstrumentDown(wxCommandEvent &event);
  void OnDashboarddefaultFont(wxCommandEvent &event);
  void OnDistanceUnitSelect(wxCommandEvent &event);
  void SaveDashboardConfig();
  void RecalculateSize();

  wxArrayOfDashboard m_config;
  wxFontPickerCtrl *m_font_picker_title;
  wxFontPickerCtrl *m_font_picker_data;
  wxFontPickerCtrl *m_font_picker_label;
  wxFontPickerCtrl *m_font_picker_small;
  wxSpinCtrl *m_spin_speed_max;
  wxSpinCtrl *m_spin_cog_damp;
  wxSpinCtrl *m_spin_sog_damp;
  wxSpinCtrl *m_spin_aws_damp;
  wxSpinCtrl *m_spin_awa_damp;
  wxChoice *m_choice_utc_offset;
  wxChoice *m_choice_speed_unit;
  wxChoice *m_choice_depth_unit;
  wxSpinCtrlDouble *m_spin_dbt_offset;
  wxChoice *m_choice_distance_unit;
  wxChoice *m_choice_wind_speed_unit;
  wxCheckBox *m_use_intern_sum_log;
  wxStaticText *m_sum_log_unit;
  wxTextCtrl *m_sum_log_value;
  wxCheckBox *m_use_true_winddata;
  wxChoice *m_choice_temp_unit;

private:
  void UpdateDashboardButtonsState();
  void UpdateButtonsState();
  int curSel;
  wxListCtrl *m_pListCtrlDashboards;
  wxBitmapButton *m_pButtonAddDashboard;
  wxBitmapButton *m_pButtonDeleteDashboard;
  wxPanel *m_pPanelDashboard;
  wxTextCtrl *m_pTextCtrlCaption;
  wxCheckBox *m_pCheckBoxIsVisible;
  wxChoice *m_pChoiceOrientation;
  wxListCtrl *m_pListCtrlInstruments;
  wxButton *m_pButtonAdd;
  wxButton *m_pButtonEdit;
  wxButton *m_pButtonDelete;
  wxButton *m_pButtonUp;
  wxButton *m_pButtonDown;
  wxButton *m_pButtondefaultFont;
};

class AddInstrumentDlg : public wxDialog {
public:
  AddInstrumentDlg(wxWindow *pparent, wxWindowID id);
  ~AddInstrumentDlg() override = default;

  unsigned int GetInstrumentAdded();

private:
  wxListCtrl *m_pListCtrlInstruments;
};

enum { ID_DASHBOARD_WINDOW };

enum {
  ID_DASH_PREFS = 999,
  ID_DASH_VERTICAL,
  ID_DASH_HORIZONTAL,
  ID_DASH_RESIZE,
  ID_DASH_UNDOCK
};

class DashboardWindow : public wxWindow {
public:
  DashboardWindow(wxWindow *pparent, wxWindowID id, wxAuiManager *auimgr,
                  dashboard_pi *plugin, int orient,
                  DashboardWindowContainer *mycont);
  ~DashboardWindow() override;

  void SetColorScheme(PI_ColorScheme cs);
  void SetSizerOrientation(int orient);
  int GetSizerOrientation();
  void OnSize(wxSizeEvent &evt);
  void OnContextMenu(wxContextMenuEvent &evt);
  void OnContextMenuSelect(wxCommandEvent &evt);

  void OnMouseEvent(wxMouseEvent &event);

#ifdef __ANDROID__
  void OnEvtPinchGesture(wxQT_PinchGestureEvent &event);
  void OnEvtPanGesture(wxQT_PanGestureEvent &event);
#endif

  bool isInstrumentListEqual(const wxArrayInt &list);
  void SetInstrumentList(wxArrayInt list,
                         wxArrayOfInstrumentProperties *InstrumentPropertyList);
  void SendSentenceToAllInstruments(DASH_CAP st, double value, wxString unit);
  void SendSatInfoToAllInstruments(int cnt, int seq, wxString talk,
                                   SAT_INFO sats[4]);
  void SendUtcTimeToAllInstruments(wxDateTime value);

  // Default FloatingPosition (100.100) included.
  void ChangePaneOrientation(int orient, bool updateAUImgr, int fpx = 100,
                             int fpy = 100);
  /*TODO: OnKeyPress pass event to main window or disable focus*/

  DashboardWindowContainer *m_Container;

  bool m_binPinch;
  bool m_binPan;

  wxPoint m_resizeStartPoint;
  wxSize m_resizeStartSize;
  bool m_binResize;
  bool m_binResize2;

private:
  wxAuiManager *m_pauimgr;
  dashboard_pi *m_plugin;

  // wx2.9      wxWrapSizer*          itemBoxSizer;
  wxBoxSizer *itemBoxSizer;
  wxArrayOfInstrument m_ArrayOfInstrument;

  wxButton *m_tButton;
};

#include "wx/button.h"
#include "wx/fontdata.h"

//-----------------------------------------------------------------------------
// OCPNFontButton: a button which brings up a wxFontDialog
//-----------------------------------------------------------------------------

class OCPNFontButton : public wxButton {
public:
  OCPNFontButton() = default;
  OCPNFontButton(wxWindow *parent, wxWindowID id, const wxFontData &initial,
                 const wxPoint &pos = wxDefaultPosition,
                 const wxSize &size = wxDefaultSize,
                 long style = wxFONTBTN_DEFAULT_STYLE,
                 const wxValidator &validator = wxDefaultValidator,
                 const wxString &name = wxFontPickerWidgetNameStr) {
    Create(parent, id, initial, pos, size, style, validator, name);
  }

  [[nodiscard]] virtual wxColour GetSelectedColour() const {
    return m_data.GetColour();
  }
  virtual void SetSelectedFont(const wxFont &font) {
    m_data.SetChosenFont(font);
    m_selectedFont = m_data.GetChosenFont();
    UpdateFont();
  }
  virtual void SetSelectedColour(const wxColour &colour) {
    m_data.SetColour(colour);
    UpdateFont();
  }

  ~OCPNFontButton() override = default;

public:  // API extensions specific for OCPNFontButton
  // user can override this to init font data in a different way
  // virtual void InitFontData();

  // returns the font data shown in wxFontDialog
  wxFontData *GetFontData() { return &m_data; }

  // get the font chosen
  [[nodiscard]] wxFont GetSelectedFont() const { return m_selectedFont; }

public:
  bool Create(wxWindow *parent, wxWindowID id, const wxFontData &initial,
              const wxPoint &pos = wxDefaultPosition,
              const wxSize &size = wxDefaultSize,
              long style = wxFONTBTN_DEFAULT_STYLE,
              const wxValidator &validator = wxDefaultValidator,
              const wxString &name = wxFontPickerWidgetNameStr);

  void OnButtonClick(wxCommandEvent &);

protected:
  void UpdateFont();

  wxFontData m_data;

  wxFont m_selectedFont;
};

#endif  // DASHBOARDPI_H_
