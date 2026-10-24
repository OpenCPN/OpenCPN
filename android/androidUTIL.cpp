/***************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  OpenCPN Android support utilities
 * Author:   David Register
 *
 ***************************************************************************
 *   Copyright (C) 2015 by David S. Register                               *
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
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 **************************************************************************/
#include "wx/wxprec.h"

#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif  // precompiled headers

#include <sstream>

#include <wx/tokenzr.h>
#include <wx/aui/aui.h>
#include <wx/config.h>
#include <wx/fontpicker.h>
#include <wx/filepicker.h>
#include <wx/zipstrm.h>
#include <wx/textwrapper.h>
#include <wx/matrix.h>
#include "wx/evtloop.h"

#include <QtAndroidExtras/QAndroidJniObject>
#include <QtAndroidExtras/QAndroidJniEnvironment>
#include "o_sound/o_sound.h"
#include "o_sound/android_sound.h"

#include "model/ais_state_vars.h"
#include "model/cmdline.h"
#include "model/comm_drv_n0183_android_bt.h"
#include "model/comm_drv_n0183_android_int.h"
#include "model/comm_drv_n0183_serial.h"
#include "model/comm_navmsg_bus.h"
#include "model/config_vars.h"
#include "model/gui_vars.h"
#include "model/idents.h"
#include "model/logger.h"
#include "model/multiplexer.h"
#include "model/nav_object_database.h"
#include "model/navobj_db.h"
#include "model/own_ship.h"
#include "model/plugin_comm.h"
#include "model/plugin_loader.h"
#include "model/routeman.h"
#include "model/select.h"

#include "about.h"
#include "ais_target_alert_dlg.h"
#include "ais_target_list_dlg.h"
#include "ais_target_query_dlg.h"
#include "androidUTIL.h"
#include "AndroidBridge.h"
#include "canvas_options.h"
#include "chartdb.h"
#include "chartdbs.h"
#include "chcanv.h"
#include "config.h"
#include "dychart.h"
#include "gl_chart_canvas.h"
#include "gui_lib.h"
#include "ienc_toolbar.h"
#include "mark_info.h"
#include "mui_bar.h"
#include "navutil.h"
#include "nmea0183.h"
#include "model/nmea_ctx_factory.h"
#include "ocpn_frame.h"
#include "ocpn_platform.h"
#include "ocpn_plugin.h"
#include "options.h"
#include "routemanagerdialog.h"
#include "route_prop_dlg_impl.h"
#include "s52plib.h"
#include "s52s57.h"
#include "s52utils.h"
#include "s57_query_dlg.h"
#include "tc_win.h"
#include "toolbar.h"
#include "toolbar.h"
#include "track_prop_dlg.h"
#ifdef HAVE_DIRENT_H
#include "dirent.h"
#endif

#include "android_jvm.h"

#include "lunasvg.h"

const wxString AndroidSuppLicense = wxT(
    "<br><br>The software included in this product contains copyrighted "
    "software that is licensed under the GPL.")
    wxT("A copy of that license is shown above.") wxT(
        "You may obtain the complete Corresponding Source code from us for ")
        wxT("a period of three years after our last shipment of this product, ")
            wxT("by sending a money order or check for $5 to:<br><br>")
                wxT("GPL Compliance Division<br>") wxT("Dyad Inc.<br>")
                    wxT("31 Ocean Reef Dr<br>") wxT("# C101-449<br>")
                        wxT("Key Largo, FL 33037-5282<br>")
                            wxT("United States<br><br>")
                                wxT("Please write “source for OpenCPN Version "
                                    "{insert version here} in the memo line of "
                                    "your payment.<br><br>");

#if !defined(NAN)
static const long long lNaN = 0xfff8000000000000;
#define NAN (*(double *)&lNaN)
#endif

class androidUtilHandler;
class PlugInManager;

extern MyFrame *gFrame;
extern const wxEventType wxEVT_OCPN_DATASTREAM;
// extern const wxEventType wxEVT_DOWNLOAD_EVENT;

static SendMsgFunc s_send_msg_func;
wxEvtHandler *s_pAndroidGPSIntMessageConsumer;
wxEvtHandler *s_pAndroidBTNMEAMessageConsumer;

extern AISTargetQueryDialog *g_pais_query_dialog_active;
extern AISTargetListDialog *g_pAISTargetList;
// extern MarkInfoImpl              *pMarkPropDialog;
extern RoutePropDlgImpl *pRoutePropDialog;
extern TrackPropDlg *pTrackPropDialog;
extern S57QueryDialog *g_pObjectQueryDialog;
extern options *g_options;
extern bool g_bSuspended;
androidUtilHandler *g_androidUtilHandler;
extern wxDateTime g_start_time;
extern RouteManagerDialog *pRouteManagerDialog;
extern About *g_pAboutDlgLegacy;
extern bool g_bFullscreen;
extern OCPNPlatform *g_Platform;

// Static globals
extern ChartDB *ChartData;
extern MyConfig *pConfig;

//   Preferences globals
extern bool g_bShowOutlines;
extern bool g_bShowChartBar;
extern bool g_bShowDepthUnits;
extern bool g_bskew_comp;
extern bool g_bopengl;
extern bool g_bsmoothpanzoom;
extern int g_chart_zoom_modifier_raster;
extern int g_NMEAAPBPrecision;

extern wxString *pInit_Chart_Dir;

extern bool g_bDisplayGrid;

extern int g_iNavAidRadarRingsNumberVisible;
extern float g_fNavAidRadarRingsStep;
extern int g_pNavAidRadarRingsStepUnits;
extern bool g_bWayPointPreventDragging;

extern bool g_bPreserveScaleOnX;
extern bool g_bPlayShipsBells;
extern int g_iSoundDeviceIndex;
extern bool g_bFullscreenToolbar;

extern int g_OwnShipIconType;
extern double g_n_ownship_length_meters;
extern double g_n_ownship_beam_meters;
extern double g_n_gps_antenna_offset_y;
extern double g_n_gps_antenna_offset_x;
extern int g_n_ownship_min_mm;

extern bool g_bEnableZoomToCursor;
extern bool g_bHighliteTracks;
extern double g_TrackIntervalSeconds;

extern bool g_bAdvanceRouteWaypointOnArrivalOnly;

extern int g_cm93_zoom_factor;

extern int g_COGAvgSec;

extern bool g_bCourseUp;
extern bool g_bLookAhead;

extern double g_ownship_predictor_minutes;
extern double g_ownship_HDTpredictor_miles;

extern bool g_bQuiltEnable;
extern bool g_bFullScreenQuilt;
extern bool g_bConfirmObjectDelete;

#if wxUSE_XLOCALE || !wxCHECK_VERSION(3, 0, 0)
extern wxLocale *plocale_def_lang;
#endif

extern bool g_fog_overzoom;
extern double g_overzoom_emphasis_base;
extern bool g_oz_vector_scale;
extern bool g_bShowStatusBar;

extern ocpnGLOptions g_GLOptions;

extern s52plib *ps52plib;

extern wxString g_locale;

extern ChartGroupArray *g_pGroupArray;

extern bool g_bUIexpert;
//    Some constants
#define ID_CHOICE_NMEA wxID_HIGHEST + 1

// extern wxArrayString *EnumerateSerialPorts(void);           // in chart1.cpp

extern std::vector<std::string> TideCurrentDataSet;
extern wxString g_TCData_Dir;

extern AisDecoder *g_pAIS;

extern options *g_pOptions;

extern bool g_bresponsive;
extern bool g_bAutoHideToolbar;
extern int g_nAutoHideToolbar;
extern int g_GUIScaleFactor;
extern int g_ChartScaleFactor;

extern std::vector<size_t> g_config_display_size_mm;
extern bool g_config_display_size_manual;

extern Multiplexer *g_pMUX;
extern bool b_inCloseWindow;
extern bool g_config_display_size_manual;
extern MarkInfoDlg *g_pMarkInfoDialog;
extern PlugInManager *g_pi_manager;
extern iENCToolbar *g_iENCToolbar;
extern int g_iENCToolbarPosX;
extern int g_iENCToolbarPosY;
extern ocpnFloatingToolbarDialog *g_MainToolbar;
extern int g_maintoolbar_x;
extern int g_maintoolbar_y;
extern long g_maintoolbar_orient;
extern int g_restore_stackindex;
extern int g_restore_dbindex;
extern ChartStack *pCurrentStack;
extern Select *pSelect;
extern WayPointman *pWayPointMan;
extern bool g_bCruising;
extern bool g_bAutoAnchorMark;
extern wxAuiManager *g_pauimgr;
extern wxString g_AisTargetList_perspective;

extern arrayofCanvasPtr g_canvasArray;

//      Globals, accessible only to this module

static bool b_androidBusyShown;
static double g_androidDensity;

bool g_bExternalApp;

wxString g_androidFilesDir;
wxString g_androidCacheDir;
wxString g_androidExtFilesDir;
wxString g_androidExtCacheDir;
wxString g_androidExtStorageDir;
wxString g_androidGetFilesDirs0;
wxString g_androidGetFilesDirs1;
wxString g_androidDownloadDirectory;
wxString g_androidDocumentsDirectory;
wxString g_android_Device_Model;

int g_mask;
int g_sel;
int g_ActionBarHeight;
int g_follow_state;
bool g_track_active;
bool bGPSEnabled;

wxSize config_size;

bool s_bdownloading;
wxString s_requested_url;
wxEvtHandler *s_download_evHandler;
wxString s_download_destination;

bool g_running;
bool g_bstress1;
extern int g_GUIScaleFactor;

wxString g_deviceInfo;

int s_androidMemTotal;
int s_androidMemUsed;
bool g_backEnabled;
bool g_bFullscreenSave;
bool s_optionsActive;

extern bool g_btrackContinuous;
extern wxString ChartListFileName;

void doAndroidPersistShutdownState();

bool bInConfigChange;

// AudioDoneCallback s_soundCallBack;
// void *s_soundData;
o_sound_private::AndroidSound *s_soundPlaying;

bool g_detect_smt590;
bool g_detect_SMT63x;
int g_orientation;
int g_Android_SDK_Version;
MigrateAssistantDialog *g_migrateDialog;

bool g_android_import_active;
bool g_android_import_islayer;
bool g_android_import_ispersistent;

bool g_isTerminating;

//  Global variables and functions related to async callbacks from Java side
int g_android_sequence = 0;
std::unordered_map<int, std::function<int(int, const std::string)>>
    android_callback_map;
std::unordered_map<int, AndroidRequestState> g_request_state;

//** Main thread java JVM. Worker threads needs to set up their own. */
extern JavaVM *java_vm;

//      Some dummy devices to ensure plugins have static access to these classes
//      not used elsewhere
wxFontPickerEvent g_dummy_wxfpe;
wxTransformMatrix g_dummy_transform;

#define ANDROID_EVENT_TIMER 4389
#define ANDROID_STRESS_TIMER 4388
#define ANDROID_RESIZE_TIMER 4387

#define ACTION_NONE -1
#define ACTION_RESIZE_PERSISTENTS 1
#define ACTION_FILECHOOSER_END 3
#define ACTION_COLORDIALOG_END 4
#define ACTION_POSTASYNC_END 5
#define ACTION_MIGRATE_SAF_PERMISSION_END 6
#define ACTION_SIMPLEOK_DIALOG_END 7
#define ACTION_SIMPLEYESNO_DIALOG_END 8

#define SCHEDULED_EVENT_CLEAN_EXIT 5498
#define ID_CMD_PERSIST_DATA 5499
#define SCHEDULED_EVENT_UPDATE_RMD 5500

// Implement a small function missing from Android API 16, or so.
// FIXME This can go away when Android MIN_SDK is raised to 19 (KitKat)
int futimens(int fd, const struct timespec times[2]) {
  return utimensat(fd, nullptr, times, 0);
}

// Event handler for Raw NMEA messages coming from Java upstream
class AndroidNMEAEvent : public wxEvent {
public:
  AndroidNMEAEvent(wxEventType commandType, int id);
  ~AndroidNMEAEvent();

  // accessors
  void SetPayload(std::shared_ptr<std::vector<unsigned char>> data);
  std::shared_ptr<std::vector<unsigned char>> GetPayload();

  // required for sending with wxPostEvent()
  wxEvent *Clone() const;

private:
  std::shared_ptr<std::vector<unsigned char>> m_payload;
};

wxDEFINE_EVENT(wxEVT_ANDROID_NMEA_RAW, AndroidNMEAEvent);

AndroidNMEAEvent::AndroidNMEAEvent(wxEventType commandType, int id = 0)
    : wxEvent(id, commandType) {};

AndroidNMEAEvent::~AndroidNMEAEvent() {};

void AndroidNMEAEvent::SetPayload(
    std::shared_ptr<std::vector<unsigned char>> data) {
  m_payload = data;
}
std::shared_ptr<std::vector<unsigned char>> AndroidNMEAEvent::GetPayload() {
  return m_payload;
}

// required for sending with wxPostEvent()
wxEvent *AndroidNMEAEvent::Clone() const {
  AndroidNMEAEvent *newevent = new AndroidNMEAEvent(*this);
  newevent->m_payload = this->m_payload;
  return newevent;
};

const char wxMessageBoxCaptionStr[] = "Message";

BEGIN_EVENT_TABLE(androidUtilHandler, wxEvtHandler)
EVT_TIMER(ANDROID_EVENT_TIMER, androidUtilHandler::onTimerEvent)
// EVT_TIMER(ANDROID_RESIZE_TIMER, androidUtilHandler::OnResizeTimer)
EVT_COMMAND(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED,
            androidUtilHandler::OnScheduledEvent)

END_EVENT_TABLE()

androidUtilHandler::androidUtilHandler(DriverListener &listener)
    : m_listener(listener) {
  m_eventTimer.SetOwner(this, ANDROID_EVENT_TIMER);
  m_stressTimer.SetOwner(this, ANDROID_STRESS_TIMER);
  m_resizeTimer.SetOwner(this, ANDROID_RESIZE_TIMER);

  m_bskipConfirm = false;

  LoadAuxClasses();

  // Prepare the wxEventHandler to accept events from upstream
  Bind(wxEVT_ANDROID_NMEA_RAW, &androidUtilHandler::handle_N0183_MSG, this);
  Bind(wxEVT_ANDROID_JSON, &androidUtilHandler::OnJsonNativeEvent, this);
}

void OnMyCustomEvent(wxCommandEvent &event) {
  wxLogMessage("Received: %s (ID: %d)", event.GetString(), event.GetInt());
}

androidUtilHandler::~androidUtilHandler() {
  Unbind(wxEVT_ANDROID_NMEA_RAW, &androidUtilHandler::handle_N0183_MSG, this);
}

void androidUtilHandler::handle_N0183_MSG(AndroidNMEAEvent &event) {
  auto p = event.GetPayload();
  std::vector<unsigned char> *payload = p.get();

  // Extract the NMEA0183 sentence
  std::string full_sentence = std::string(payload->begin(), payload->end());

  if ((full_sentence[0] == '$') || (full_sentence[0] == '!')) {  // Sanity check
    std::string identifier;
    // We notify based on full message, including the Talker ID
    identifier = full_sentence.substr(1, 5);

    // notify message listener
    auto address = std::make_shared<NavAddr>(NavAddr0183("Android_RAW"));
    auto msg =
        std::make_shared<const Nmea0183Msg>(identifier, full_sentence, address);
    m_listener.Notify(std::move(msg));
  }
}
void androidUtilHandler::OnJsonNativeEvent(wxThreadEvent &event) {
  std::string jsonText = event.GetString().ToStdString();

  try {
    nlohmann::json msg = nlohmann::json::parse(jsonText);
    std::string eventName = msg.value("event", "");
    if (eventName.empty()) {
      qDebug() << "JNI EVENT ERROR: missing event name";
      return;
    }

    // qDebug() << "ANDROID EVENT:" << QString::fromStdString(eventName);
    //-------------------------------------------------
    //  Dispatch events here
    //-------------------------------------------------

    // Higher frequency callbacks first.
    if (eventName == "GPS_server_RX") {  // Android Internal GPS receiver
      auto sentence = msg.value("sentence", "");
      wxEvtHandler *consumer = s_pAndroidGPSIntMessageConsumer;
      if (consumer && sentence.length()) {
        auto buffer = std::make_shared<std::vector<unsigned char>>();
        std::vector<unsigned char> *vec = buffer.get();
        for (int i = 0; i < sentence.length(); i++) vec->push_back(sentence[i]);

        CommDriverN0183AndroidIntEvent Nevent(
            wxEVT_COMMDRIVER_N0183_ANDROID_INT, 0);
        Nevent.SetPayload(buffer);
        consumer->AddPendingEvent(Nevent);
      }
      return;
    }

    if (eventName == "Bluetooth_RX") {  // Bluetooth
      wxEvtHandler *consumer = s_pAndroidBTNMEAMessageConsumer;
      if (consumer) {
        std::string sentence = msg.value("sentence", "");
        const char *string = sentence.c_str();

        auto buffer = std::make_shared<std::vector<unsigned char>>();
        std::vector<unsigned char> *vec = buffer.get();

        for (int i = 0; i < strlen(string); i++) vec->push_back(string[i]);
        vec->push_back('\r');
        vec->push_back('\n');

        CommDriverN0183AndroidBTEvent Nevent(wxEVT_COMMDRIVER_N0183_ANDROID_BT,
                                             0);
        Nevent.SetPayload(buffer);
        consumer->AddPendingEvent(Nevent);
      }
      return;
    }

    if (eventName == "Serial_RX") {  // USB Serial ports
      if (s_send_msg_func) {
        std::string s = msg.value("sentence", "");
        s_send_msg_func(std::vector<unsigned char>(s.begin(), s.end()));
      }
      return;
    }

    if (eventName == "Arb_NMEA_RX") {  // SailTimer support
      wxEvtHandler *consumer = g_androidUtilHandler;
      if (consumer) {
        std::string sentence = msg.value("sentence", "");
        const char *string = sentence.c_str();

        auto buffer = std::make_shared<std::vector<unsigned char>>();
        std::vector<unsigned char> *vec = buffer.get();

        for (int i = 0; i < strlen(string); i++) vec->push_back(string[i]);
        vec->push_back('\r');
        vec->push_back('\n');

        AndroidNMEAEvent Nevent(wxEVT_ANDROID_NMEA_RAW, 0);
        Nevent.SetPayload(buffer);
        consumer->AddPendingEvent(Nevent);
      }
      return;
    }

    // Lifecycle callbacks
    if (eventName == "onStart") {
      androidOnStart();
      return;
    }

    if (eventName == "onResume") {
      androidOnResume();
      return;
    }

    if (eventName == "onPause") {
      androidOnPause();
      return;
    }

    if (eventName == "onStop") {
      androidOnStop();
      return;
    }

    if (eventName == "onDestroy") {
      androidOnDestroy();
      return;
    }

    if (eventName == "rotationChanged") {
      int width = msg.value("width", 0);
      int height = msg.value("height", 0);
      qDebug() << "Rotation event:" << width << height;

      // TODO:
      // Route into core message bus
      // or direct handler

      return;
    }

    // Downloader support
    if (eventName == "DOWNLOAD_PROGRESS") {
      int status = msg.value("dl_status", 0);
      std::string url = msg.value("dl_url", "");
      setDownloadStatus(status, url);
      return;
    }

    if (eventName == "Resize_Frame_on_insets") {
      if (gFrame) {
        wxSize targetSize = getAndroidDisplayDimensions();
        qDebug() << "Resizing" << targetSize.x << targetSize.y;
        gFrame->SetSize(targetSize);
      }
      return;
    }

    //  SAF callbacks
    if (eventName == "safFileOpenCancelled") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "safFileOpenSelected") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "safFileCreateCancelled") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "safFileCreateSelected") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    //--------------------------------------------------------------
    if (eventName == "privateDirSelected") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "privateFileSelected") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "fileDomainSelected") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "simpleOKDialogResponse") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "simpleYesNoDialogResponse") {
      int seq = msg.value("seq", -1);
      if (seq < 0) return;

      auto it = android_callback_map.find(seq);
      if (it == android_callback_map.end()) return;

      int cbr = (it->second)(seq, jsonText);
      android_callback_map.erase(it);

      return;
    }

    if (eventName == "PROCESS_SAILTIMER") {
      double wind_angle_mag = msg.value("wda", 0);
      double wind_speed = msg.value("wsa", 0);
      ProcessSailTimer(wind_angle_mag, wind_speed);
      return;
    }

    //------------------------------------------------------------------
    if (eventName == "menuAction") {
      auto action = msg.value("action", "");

      // If in Route Create/Finish, disable all other menu items
      if (gFrame && (gFrame->GetFocusCanvas()->m_routeState > 1) &&
          (action != "route_create") && (action != "route_finish")) {
        return;
      }

      wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
      evt.SetId(-1);

      if (action == "action_follow") evt.SetId(ID_MENU_NAV_FOLLOW);
      if (action == "action_rmd") evt.SetId(ID_MENU_ROUTE_MANAGER);
      if (action == "route_create") evt.SetId(ID_MENU_ROUTE_NEW);
      if (action == "route_finish") evt.SetId(ID_MENU_ROUTE_NEW);
      if (action == "Settings_basic") evt.SetId(ID_MENU_SETTINGS_BASIC);
      if (action == "track_toggle") evt.SetId(ID_MENU_NAV_TRACK);
      if (action == "MOB_activate") evt.SetId(ID_MENU_MARK_MOB);
      if (action == "tides_toggle") evt.SetId(ID_MENU_SHOW_TIDES);
      if (action == "currents_toggle") evt.SetId(ID_MENU_SHOW_CURRENTS);
      if (action == "enc_text_toggle") evt.SetId(ID_MENU_ENC_TEXT);
      if (action == "enc_soundings_toggle") evt.SetId(ID_MENU_ENC_SOUNDINGS);
      if (action == "enc_lights_toggle") evt.SetId(ID_MENU_ENC_LIGHTS);

      if (evt.GetId() >= 0) gFrame->GetEventHandler()->AddPendingEvent(evt);
      return;
    }

    if (eventName == "ID_CMD_POST_JSON_TO_PLUGINS") {
      wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
      evt.SetId(ID_CMD_POST_JSON_TO_PLUGINS);
      std::string sparm = msg.value("json_msg", "{}");
      wxString wx_sparm(sparm.c_str());
      evt.SetString(wx_sparm);

      if (gFrame) {
        qDebug() << "add event" << ID_CMD_POST_JSON_TO_PLUGINS
                 << wx_sparm.mbc_str();
        gFrame->GetEventHandler()->AddPendingEvent(evt);
      } else
        qDebug() << "No frame for EventCmdString";
      return;
    }

    if (eventName == "ID_CMD_NULL_REFRESH") {
      wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
      evt.SetId(ID_CMD_NULL_REFRESH);
      std::string sparm = msg.value("settings", "");
      wxString wx_sparm(sparm.c_str());
      evt.SetString(wx_sparm);

      if (gFrame) {
        qDebug() << "add event" << ID_CMD_NULL_REFRESH << wx_sparm.mbc_str();
        gFrame->GetEventHandler()->AddPendingEvent(evt);
      } else
        qDebug() << "No frame for EventCmdString";
      return;
    }

    if (eventName == "ID_CMD_APPLY_SETTINGS") {
      wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
      evt.SetId(ID_CMD_APPLY_SETTINGS);
      std::string sparm = msg.value("settings", "");
      wxString wx_sparm(sparm.c_str());
      evt.SetString(wx_sparm);

      if (gFrame) {
        qDebug() << "add event" << ID_CMD_APPLY_SETTINGS << wx_sparm.mbc_str();
        gFrame->GetEventHandler()->AddPendingEvent(evt);
      } else
        qDebug() << "No frame for EventCmdString";
      return;
    }

    if (eventName == "ID_CMD_SETVP") {
      wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
      evt.SetId(ID_CMD_SETVP);
      std::string sparm = msg.value("vp_string", "");
      wxString wx_sparm(sparm.c_str());
      evt.SetString(wx_sparm);

      if (gFrame) {
        qDebug() << "add event" << ID_CMD_SETVP << wx_sparm.mbc_str();
        gFrame->GetEventHandler()->AddPendingEvent(evt);
      } else
        qDebug() << "No frame for EventCmdString";
      return;
    }

    if (eventName == "NOTIFY_FULLSCREEN_EVENT") {
      int state = msg.value("screen_state", 0);
      g_bFullscreen = (state == 1);
      qDebug() << "Notify g_bFullscreen: " << g_bFullscreen;
      return;
    }

    if (eventName == "ON_SOUND_DONE") {
      if (s_soundPlaying) {
        s_soundPlaying->OnSoundDone();
        s_soundPlaying = 0;
      }
      return;
    }

    //------------------------------------------------------------------

    // Default, eventName not found
    qDebug() << "JNI EVENT WARNING: unknown event"
             << QString::fromStdString(eventName);

  } catch (const std::exception &e) {
    qDebug() << "JNI EVENT EXCEPTION:" << e.what();
  }
}

nlohmann::json dispatchSyncQuery(nlohmann::json query) {
  nlohmann::json result;
  try {
    const std::string action = query.value("query", "");

    if (action == "GET_VP") {
      if (gFrame->GetPrimaryCanvas()) {
        ViewPort vp = gFrame->GetPrimaryCanvas()->GetVP();
        LLBBox vbox = vp.GetBBox();

        result["clat"] = vp.clat;
        result["clon"] = vp.clon;
        result["scale"] = vp.view_scale_ppm;
        result["glat"] = gLat;
        result["glon"] = gLon;

        result["maxlat"] = vbox.GetMaxLat();
        result["maxlon"] = vbox.GetMaxLon();
        result["minlat"] = vbox.GetMinLat();
        result["minlon"] = vbox.GetMinLon();
      }
    } else if (action == "GET_TLW") {
      int n_tlw = 0;
      wxWindowList::compatibility_iterator node = wxTopLevelWindows.GetFirst();
      while (node) {
        wxWindow *win = node->GetData();
        if (win->IsShown() && !dynamic_cast<CanvasOptions *>(win)) n_tlw++;
        node = node->GetNext();
      }
      result["n_tlw"] = n_tlw;
    } else if (action == "PROCESS_BACK") {
      wxTheApp->CallAfter([]() {
        wxWindow *win_process = 0;
        wxWindowList::compatibility_iterator node =
            wxTopLevelWindows.GetFirst();
        while (node) {
          wxWindow *win = node->GetData();
          if (win->IsShown()) {
            // Skip CanvasOptions dialog  and main OCPN frame
            if (!dynamic_cast<CanvasOptions *>(win) &&
                !dynamic_cast<MyFrame *>(win)) {
              win_process = win;
              break;
            }
          }
          node = node->GetNext();
        }
        if (win_process) {
          win_process->Close(false);
        }
      });
      result["n_proc"] = (int)1;
    }

  } catch (const nlohmann::json::exception &e) {
    qDebug() << "JNI SYNCQUERY JSON error:" << e.what();
  }

  return result;
}

void androidUtilHandler::LoadAuxClasses() {
  // We do a few little dummy class accesses here, to cause the static link to
  // wxWidgets to bring in some class members required by some plugins, that
  // would be missing otherwise.

  wxRegion a(0, 0, 1, 1);
  wxRegion b(0, 0, 2, 2);
  bool c = a.IsEqual(b);

  wxFilePickerCtrl *pfpc = new wxFilePickerCtrl();

  wxZipEntry *entry = new wxZipEntry();

  wxSplitterWindow *swin = new wxSplitterWindow();
}

void androidUtilHandler::onTimerEvent(wxTimerEvent &event) {
  qDebug() << "onTimerEvent" << m_action;

  switch (m_action) {
    case ACTION_RESIZE_PERSISTENTS:  //  Handle rotation/resizing of persistent
                                     //  dialogs

      // AIS Target Query
      if (g_pais_query_dialog_active) {
        qDebug() << "AISB";

        bool bshown = g_pais_query_dialog_active->IsShown();
        g_pais_query_dialog_active->Hide();
        g_pais_query_dialog_active->RecalculateSize();
        if (bshown) {
          qDebug() << "AISC";
          g_pais_query_dialog_active->Show();
          g_pais_query_dialog_active->Raise();
        }
      }

      // Route Props
      if (RoutePropDlgImpl::getInstanceFlag()) {
        bool bshown = pRoutePropDialog->IsShown();
        if (bshown) {
          pRoutePropDialog->Hide();
          pRoutePropDialog->RecalculateSize();
          pRoutePropDialog->Show();
        } else {
          pRoutePropDialog->Destroy();
          pRoutePropDialog = NULL;
        }
      }

      // Track Props
      if (TrackPropDlg::getInstanceFlag()) {
        bool bshown = pTrackPropDialog->IsShown();
        if (bshown) {
          pTrackPropDialog->Hide();
          pTrackPropDialog->RecalculateSize();
          pTrackPropDialog->Show();
        } else {
          pTrackPropDialog->Destroy();
          pTrackPropDialog = NULL;
        }
      }

      // Mark Props

      if (g_pMarkInfoDialog) {
        bool bshown = g_pMarkInfoDialog->IsShown();
        g_pMarkInfoDialog->Hide();
        g_pMarkInfoDialog->RecalculateSize();
        if (bshown) {
          if (g_pMarkInfoDialog->m_SaveDefaultDlg) {
            g_pMarkInfoDialog->m_SaveDefaultDlg->Destroy();
            g_pMarkInfoDialog->m_SaveDefaultDlg = NULL;
          }
          g_pMarkInfoDialog->Show();
        }
      }

      // ENC Object Query
      if (g_pObjectQueryDialog) {
        bool bshown = g_pObjectQueryDialog->IsShown();
        g_pObjectQueryDialog->Hide();
        g_pObjectQueryDialog->RecalculateSize();
        if (bshown) {
          g_pObjectQueryDialog->Show();
        }
      }

      // AIS Target List dialog
      if (g_pAISTargetList) {
        qDebug() << "ATLA";
        bool bshown = g_pAISTargetList->IsShown();
        g_pAISTargetList->Hide();
        g_pAISTargetList->RecalculateSize();
        if (bshown) {
          qDebug() << "ATLB";
          g_pAISTargetList->Show();
          g_pAISTargetList->Raise();
        }
      }

      // Tide/Current window
      if (gFrame->GetPrimaryCanvas() &&
          gFrame->GetPrimaryCanvas()->getTCWin()) {
        bool bshown = gFrame->GetPrimaryCanvas()->getTCWin()->IsShown();
        gFrame->GetPrimaryCanvas()->getTCWin()->Hide();
        gFrame->GetPrimaryCanvas()->getTCWin()->RecalculateSize();
        if (bshown) {
          gFrame->GetPrimaryCanvas()->getTCWin()->Show();
          gFrame->GetPrimaryCanvas()->getTCWin()->Refresh();
        }
      }

      // Route Manager dialog
      if (RouteManagerDialog::getInstanceFlag()) {
        bool bshown = pRouteManagerDialog->IsShown();
        if (bshown) {
          pRouteManagerDialog->Hide();
          pRouteManagerDialog->RecalculateSize();
          pRouteManagerDialog->Show();
        } else {
          pRouteManagerDialog->Destroy();
          pRouteManagerDialog = NULL;
        }
      }

      // About dialog
      if (g_pAboutDlgLegacy) {
        bool bshown = g_pAboutDlgLegacy->IsShown();
        if (bshown) {
          g_pAboutDlgLegacy->Hide();
          g_pAboutDlgLegacy->RecalculateSize();
          g_pAboutDlgLegacy->Show();
        }
      }

      if (g_options) {
        g_options->RecalculateSize(g_options->GetSize().x,
                                   g_options->GetSize().y);
      }

      // Notification dialog
      if (gFrame->GetPrimaryCanvas()) {
        auto canvas = gFrame->GetPrimaryCanvas();
        if (canvas->GetNotificationsList() &&
            canvas->GetNotificationsList()->IsShown()) {
          canvas->GetNotificationsList()->Hide();
          canvas->GetNotificationsList()->RecalculateSize();
          canvas->GetNotificationsList()->ReloadNotificationList();
          canvas->GetNotificationsList()->Show();
        }
      }

      bInConfigChange = false;

      break;

    case ACTION_FILECHOOSER_END:  //  Handle polling of android Dialog
    {
      // qDebug() << "chooser poll";
      //  Get a reference to the running FileChooser
      QAndroidJniObject activity = QAndroidJniObject::callStaticObjectMethod(
          "org/qtproject/qt5/android/QtNative", "activity",
          "()Landroid/app/Activity;");

      if (!activity.isValid()) {
        // qDebug() << "onTimerEvent : Activity is not valid";
        return;
      }

      //  Call the method which tracks the completion of the Intent.
      QAndroidJniObject data = activity.callObjectMethod(
          "isFileChooserFinished", "()Ljava/lang/String;");

      jstring s = data.object<jstring>();

      JNIEnv *jenv;

      //  Need a Java environment to decode the resulting string
      if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) {
        // qDebug() << "GetEnv failed.";
      } else {
        // The string coming back will be one of:
        //  "no"   ......Intent not done yet.
        //  "cancel:"   .. user cancelled intent.
        //  "file:{file_name}"  .. user selected this file, fully qualified.
        if (!s) {
          // qDebug() << "isFileChooserFinished returned null";
        } else if ((jenv)->GetStringLength(s)) {
          const char *ret_string = (jenv)->GetStringUTFChars(s, NULL);
          //                        qDebug() << "isFileChooserFinished returned
          //                        " << ret_string;
          if (!strncmp(ret_string, "cancel:", 7)) {
            m_poll_done = true;
            m_stringResult = _T("cancel:");
          } else if (!strncmp(ret_string, "file:", 5)) {
            m_poll_done = true;
            m_stringResult = wxString(ret_string, wxConvUTF8);
          }
        }
      }

      break;
    }

    case ACTION_COLORDIALOG_END:  //  Handle polling of android Dialog
    {
      wxString result = AndroidBridge::GetInstance().Call(
          MakeCommand(0, "COLORPICKER_RESULT_CHECK"));

      std::string sresult = result.ToStdString();
      qDebug() << "COLORPICKER_RESULT_CHECK returned " << sresult.c_str();
      if (!strncmp(sresult.c_str(), "cancel:", 7)) {
        m_poll_done = true;
        m_stringResult = _T("cancel:");
      } else if (!strncmp(sresult.c_str(), "color:", 6)) {
        m_poll_done = true;
        m_stringResult = wxString(sresult.c_str(), wxConvUTF8);
      }
      break;
    }

    case ACTION_POSTASYNC_END:  //  Handle polling of android async POST task
                                //  end
    {
      wxString result = AndroidBridge::GetInstance().Call(
          MakeCommand(0, "HTTP_POST_ASYNC_RESULT_CHECK"));

      std::string sresult = result.ToStdString();
      qDebug() << "HTTP_POST_ASYNC_RESULT_CHECK returned " << sresult.c_str();
      if (strncmp(sresult.c_str(), "ACTIVE", 6)) {  // Must be done....
        m_poll_done = true;
        m_stringResult = wxString(sresult.c_str(), wxConvUTF8);
      }
      break;
    }

    case ACTION_MIGRATE_SAF_PERMISSION_END: {
      qDebug() << "SAF permission chooser poll";
      wxString result = AndroidBridge::GetInstance().Call(
          MakeCommand(0, "IS_MIGRATE_SAF_PERM_END"));
      // The string coming back will be one of:
      //  "no"   ......Intent not done yet.
      //  "cancel:"   .. user cancelled intent.
      //  "file:{file_name}"  .. user selected this file, fully qualified.
      if (!strncmp(result, "cancel:", 7)) {
        m_migratePermissionSetDone = true;
        m_stringResult = _T("cancel:");
      } else if (!strncmp(result, "file:", 5)) {
        m_migratePermissionSetDone = true;
        m_stringResult = result;
      }

      if (m_migratePermissionSetDone) {
        g_androidUtilHandler->m_action = ACTION_NONE;
        g_androidUtilHandler->m_eventTimer.Stop();

        if (g_migrateDialog)
          g_migrateDialog->onPermissionGranted(m_stringResult);
      }
      break;
    }

    default:
      break;
  }
}

/*
void androidUtilHandler::OnResizeTimer(wxTimerEvent &event) {
  if (timer_sequence == 0) {
    qDebug() << "sequence 0";
    timer_sequence++;
    //  On QT, we need to clear the status bar item texts to prevent the status
    //  bar from growing the parent frame due to unexpected width changes.
    if (gFrame->GetStatusBar()) {
      wxStatusBar *pStatusBar = gFrame->GetStatusBar();
      int widths[] = {100, 100, 2, 2, 2, 2, 2};
      // pStatusBar->SetStatusWidths( 1, widths );

      for (int i = 0; i < pStatusBar->GetFieldsCount(); i++) {
        // pStatusBar->SetStatusText(_T(""), i);
      }
    }
    //  This timer step needs to be long enough to allow Java induced size
    //  change to take effect in another thread. The results will be checked in
    //  sequence 1.
    m_resizeTimer.Start(1000, wxTIMER_ONE_SHOT);
    return;
  }

  if (timer_sequence == 1) {
    qDebug() << "sequence 1";
    timer_sequence++;

    qDebug() << "****config_size: " << config_size.x << config_size.y;
    wxSize szt = gFrame->GetSize();
    qDebug() << "****Frame Size: " << szt.x << szt.y;

    wxSize new_size = getAndroidDisplayDimensions();
    qDebug() << "****NewSize: " << new_size.x << new_size.y;

    gFrame->SetSize(config_size);
    m_resizeTimer.Start(100, wxTIMER_ONE_SHOT);
    return;

#if 0
    // Some Android devices do not correctly process the config change, and
    // properly resize the app. A slower forced config change is then necessary,
    // with lots of steps.

    // However, if we can detect the ones that do properly resize the app Frame,
    // we can skip all this.

    wxSize new_size = getAndroidDisplayDimensions();
    qDebug() << "****NewSize: " << new_size.x << new_size.y;

    if ((g_orientation == 1) || (g_orientation == 3)) {  // Portrait
      if (szt.x < szt.y)                                 // OK
        return;
    } else if ((g_orientation == 2) || (g_orientation == 4)) {  // Landscape
      if (szt.x > szt.y)                                        // OK
        return;
    }
    qDebug() << "****Force config change gFrame->SetSize(): " << config_size.x
             << config_size.y;

    wxSize fsize = wxGetDisplaySize();
    gFrame->SetClientSize(config_size);
    qDebug() << "*****:wxGetDisplaySize() " << wxGetDisplaySize().x
             << wxGetDisplaySize().y;

    timer_sequence++;
    if (!m_bskipConfirm) m_resizeTimer.Start(10, wxTIMER_ONE_SHOT);
    m_bskipConfirm = false;
    return;
#endif
  }

  if (timer_sequence == 2) {
    qDebug() << "sequence 2";
    timer_sequence++;
    return;

#if 0
    wxSize szt = gFrame->GetSize();
    qDebug() << "****Frame Size: " << szt.x << szt.y;
    m_resizeTimer.Start(10, wxTIMER_ONE_SHOT);
    qDebug() << "*****:wxGetDisplaySize() " << wxGetDisplaySize().x
             << wxGetDisplaySize().y;
    gFrame->Hide();
#endif

    return;
  }

  if (timer_sequence == 3) {
    qDebug() << "sequence 3";
    // androidConfirmSizeCorrection();
    gFrame->Show();
    timer_sequence++;
    m_resizeTimer.Start(10, wxTIMER_ONE_SHOT);
    return;
  }

  if (timer_sequence == 4) {
    qDebug() << "sequence 4";
    androidEnableRotation();

    //  Raise the resized options dialog.
    //  This has no effect if the dialog is not already shown.
    // if (g_options) g_options->Raise();

    // resizeAndroidPersistents();
    return;
  }
}
*/
int stime;

void androidUtilHandler::onStressTimer(wxTimerEvent &event) {
  g_GUIScaleFactor = -5;
  g_ChartScaleFactor = -5;
  gFrame->SetGPSCompassScale();

  s_androidMemUsed = 80;

  g_GLOptions.m_bTextureCompression = 0;
  g_GLOptions.m_bTextureCompressionCaching = 0;

  if (600 == stime++) androidTerminate();
}

void androidUtilHandler::OnScheduledEvent(wxCommandEvent &event) {
  switch (event.GetId()) {
    case SCHEDULED_EVENT_CLEAN_EXIT:
      g_isTerminating = true;

      qDebug() << "######## SCHEDULED_EVENT_CLEAN_EXIT";
      gFrame->FrameTimer1.Stop();
      gFrame->FrameTenHzTimer.Stop();
      gFrame->FrameCOGTimer.Stop();

      // Do all things necessary on shutdown
      doAndroidPersistShutdownState();

      // Allow Android life cycle events to proceed
      //  From this point on, the Qt native side is NOT safe to use.
      //   and will be terminated by Java.
      qDebug() << "######## Calling FINISH_APP";
      AndroidBridge::GetInstance().SendJson(MakeCommand(0, "FINISH_APP"));
      qDebug() << "######## FINISH_APP returned";
      break;

    case SCHEDULED_EVENT_UPDATE_RMD:
      qDebug() << "SCHEDULED_EVENT_UPDATE_RMD";
      if (pRouteManagerDialog && pRouteManagerDialog->IsShown())
        pRouteManagerDialog->UpdateLists();
      break;

    case ID_CMD_PERSIST_DATA:
      qDebug() << "CMD_PERSIST_DATA";
      if (pConfig) {
        //  Persist the config file, especially to capture the viewport
        //  location,scale etc.
        pConfig->UpdateSettings();
      }

      break;

    case ID_CMD_TRIGGER_RESIZE:
      qDebug() << "Trigger Resize";
      timer_sequence = 0;
      m_resizeTimer.Start(10, wxTIMER_ONE_SHOT);
      bInConfigChange = true;
      break;

    default:
      break;
  }
}

bool androidUtilInit(void) {
  qDebug() << "androidUtilInit()";

  auto &msgbus = NavMsgBus::GetInstance();
  g_androidUtilHandler = new androidUtilHandler(msgbus);

  //  Initialize some globals

  s_androidMemTotal = 100;
  s_androidMemUsed = 50;

  wxString dirs =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_SYSTEM_DIRS"));

  qDebug() << "dirs: " << dirs.mb_str();

  wxStringTokenizer tk(dirs, _T(";"));
  if (tk.HasMoreTokens()) {
    wxString token = tk.GetNextToken();
    if (wxNOT_FOUND != token.Find(_T("EXTAPP"))) g_bExternalApp = true;

    token = tk.GetNextToken();
    g_androidFilesDir = token;  // used for "home dir"
    token = tk.GetNextToken();
    g_androidCacheDir = token;

    token = tk.GetNextToken();
    g_androidExtFilesDir =
        token;  // used as PrivateDataDir,
                // "/storage/emulated/0/Android/data/org.opencpn.opencpn/files"
                // if app has been moved to sdcard, this gives like (on Android
                // 6) /storage/2385-1BF8/Android/data/org.opencpn.opencpn/files
    token = tk.GetNextToken();
    g_androidExtCacheDir = token;
    token = tk.GetNextToken();
    g_androidExtStorageDir = token;

    token = tk.GetNextToken();
    g_androidGetFilesDirs0 = token;
    token = tk.GetNextToken();
    g_androidGetFilesDirs1 = token;

    token = tk.GetNextToken();
    g_androidDownloadDirectory = token;
    token = tk.GetNextToken();
    g_androidDocumentsDirectory = token;
  }

  g_mask = -1;
  g_sel = -1;

  wxStringTokenizer tku(g_androidExtFilesDir, _T("/"));
  while (tku.HasMoreTokens()) {
    wxString s1 = tku.GetNextToken();

    if (s1.Find(_T("org.")) != wxNOT_FOUND) {
      if (s1 != _T("org.opencpn.opencpn")) g_bstress1 = true;
    }
  }

  g_android_sequence = 1;
  AndroidBridge::GetInstance().Initialize();

  // JNI is ready for calls from Java side, so signal it
  notifyQtReady();

  return true;
}

// #include <QAndroidJniEnvironment>
// #include <QAndroidJniObject>

#include <jni.h>
// #include <QtAndroid>

JNIEnv *getEnv() {
  if (!java_vm)  // Global
    return nullptr;

  JNIEnv *env = nullptr;

  int status =
      java_vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);

  if (status == JNI_EDETACHED) {
    // Attach current thread
    if (java_vm->AttachCurrentThread(&env, nullptr) != 0) {
      return nullptr;
    }
  }

  return env;
}

void notifyQtReady() {
  AndroidBridge::GetInstance().Call(MakeCommand(0, "NOTIFY_QT_READY"));
}

void PrepareImportAndroid(bool isLayer, bool isPersistent) {
  g_android_import_active = true;
  g_android_import_islayer = isLayer;
  g_android_import_ispersistent = isPersistent;
}

wxString androidGetIpV4Address(void) {
  wxString ipa =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_IPV4_ADDRESS"));
  return ipa;
}

wxSize getAndroidConfigSize() { return config_size; }

void resizeAndroidPersistents() {
  // return;
  qDebug() << "resizeAndroidPersistents()";

  if (g_androidUtilHandler) {
    g_androidUtilHandler->m_action = ACTION_RESIZE_PERSISTENTS;
    g_androidUtilHandler->m_eventTimer.Start(100, wxTIMER_ONE_SHOT);
  }
}

void sendNMEAMessageEvent(wxString &msg) {
  std::string string = msg.ToStdString();
  auto buffer = std::make_shared<std::vector<unsigned char>>();
  std::vector<unsigned char> *vec = buffer.get();

  for (int i = 0; i < string.size(); i++) vec->push_back(string[i]);

  AndroidNMEAEvent Nevent(wxEVT_ANDROID_NMEA_RAW, 0);
  Nevent.SetPayload(buffer);
  g_androidUtilHandler->AddPendingEvent(Nevent);
}

//      OCPNNativeLib
//      This is a set of methods which can be called from the android activity
//      context.

extern "C" {
JNIEXPORT void JNICALL Java_org_opencpn_OCPNNativeLib_ImportTmpGPX(
    JNIEnv *env, jobject obj, jstring filePath, bool isLayer,
    bool isPersistent) {
  if (!g_android_import_active) return;
  wxArrayString file_array;
  const char *string = env->GetStringUTFChars(filePath, NULL);
  file_array.Add(wxString(string));
  ImportFileArray(file_array, g_android_import_islayer,
                  g_android_import_ispersistent, "");
  g_android_import_active = false;
  g_android_import_islayer = false;
  g_android_import_ispersistent = false;

  // Update the RouteManagerDialog on the wx event loop
  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(SCHEDULED_EVENT_UPDATE_RMD);
  if (gFrame && gFrame->GetEventHandler()) {
    g_androidUtilHandler->AddPendingEvent(evt);
  }
}
}

void ProcessSailTimer(double WindAngleMagnetic, double WindSpeedKnots) {
  double wind_angle_mag = 0;
  double apparent_wind_angle = 0;

  double app_windSpeed = 0;
  double true_windSpeed = 0;
  double true_windDirection = 0;

  {
    {
      // Need to correct the Magnetic wind angle to True
      // TODO  Punt for mow
      double variation = gVar;
      // qDebug() << "gVar" << gVar;

      //  What to use for TRUE ownship head?
      // TODO Look for HDT message contents, if available
      double osHead = gCog;
      bool buseCOG = true;
      // qDebug() << "gHdt" << gHdt;

      if (!wxIsNaN(gHdt)) {
        osHead = gHdt;
        buseCOG = false;
      }

      // What SOG to use?
      double osSog = gSog;

      wind_angle_mag = WindAngleMagnetic;
      app_windSpeed = WindSpeedKnots;

      // Compute the apparent wind angle
      // If using gCog for ownship head, require speed to be > 0.2 knots
      // If not useing cGog for head, assume we must be using a true heading
      // sensor, so always valid
      if (!wxIsNaN(osHead) && ((!buseCOG) || (buseCOG && osSog > 0.2))) {
        apparent_wind_angle = wind_angle_mag - (osHead - variation);
      } else {
        apparent_wind_angle = 0;
      }
      if (apparent_wind_angle < 0) apparent_wind_angle += 360.;
      if (apparent_wind_angle > 360.) apparent_wind_angle -= 360.;

      //  Using the "Law of cosines", compute the true wind speed
      if (!wxIsNaN(osSog)) {
        true_windSpeed = sqrt(
            (osSog * osSog) + (app_windSpeed * app_windSpeed) -
            (2 * osSog * app_windSpeed * cos(apparent_wind_angle * PI / 180.)));
      } else {
        true_windSpeed = app_windSpeed;
      }

      // Rearranging the Law of cosines, we calculate True Wind Direction
      if ((!wxIsNaN(osSog)) && (!wxIsNaN(osHead)) && (osSog > 0.2) &&
          (true_windSpeed > 1)) {
        double acosTW = ((osSog * osSog) + (true_windSpeed * true_windSpeed) -
                         (app_windSpeed * app_windSpeed)) /
                        (2 * osSog * true_windSpeed);

        double twd0 = acos(acosTW) * (180. / PI);

        // OK on the beat...
        if (apparent_wind_angle > 180.) {
          true_windDirection = osHead + 180 + twd0;
        } else {
          true_windDirection = osHead + 180 - twd0;
        }
      } else {
        true_windDirection = wind_angle_mag + variation;
      }

      if (true_windDirection < 0) true_windDirection += 360.;
      if (true_windDirection > 360.) true_windDirection -= 360.;

      // qDebug() << wind_angle_mag << app_windSpeed << apparent_wind_angle <<
      // true_windSpeed << true_windDirection;

      if (g_androidUtilHandler) {
        NMEA0183 parser(NmeaCtxFactory());

        // Now make some NMEA messages
        // We dont want to pass the incoming MWD message thru directly, since it
        // is not really correct.  The angle is correct, but the speed is
        // relative.
        //  Make a new MWD sentence with calculated values
        parser.TalkerID = _T("OS");

        // MWD
        SENTENCE sntd;
        parser.Mwd.WindAngleTrue = true_windDirection;
        parser.Mwd.WindAngleMagnetic = wind_angle_mag;
        parser.Mwd.WindSpeedKnots = true_windSpeed;
        parser.Mwd.WindSpeedms = true_windSpeed * 0.5144;  // convert kts to m/s
        parser.Mwd.Write(sntd);
        sendNMEAMessageEvent(sntd.Sentence);

        // Now make two MWV sentences
        // Apparent
        SENTENCE snt;
        parser.Mwv.WindAngle = apparent_wind_angle;
        parser.Mwv.WindSpeed = app_windSpeed;
        parser.Mwv.WindSpeedUnits = _T("N");
        parser.Mwv.Reference = _T("R");
        parser.Mwv.IsDataValid = NTrue;
        parser.Mwv.Write(snt);
        sendNMEAMessageEvent(snt.Sentence);

        // True
        SENTENCE sntt;
        double true_relHead = 0;
        if (!wxIsNaN(osHead) && ((!buseCOG) || (buseCOG && osSog > 0.2)))
          true_relHead = true_windDirection - osHead;

        if (true_relHead < 0) true_relHead += 360.;
        if (true_relHead > 360.) true_relHead -= 360.;

        parser.Mwv.WindAngle = true_relHead;
        parser.Mwv.WindSpeed = true_windSpeed;
        parser.Mwv.WindSpeedUnits = _T("N");
        parser.Mwv.Reference = _T("T");
        parser.Mwv.IsDataValid = NTrue;
        parser.Mwv.Write(sntt);
        sendNMEAMessageEvent(sntt.Sentence);
      }
    }
  }
}

extern "C" {
JNIEXPORT jint JNICALL Java_org_opencpn_OCPNNativeLib_onScreenResized(
    JNIEnv *env, jobject obj, int width, int height, int toolbarHeight) {
  config_size = wxSize(width, height - toolbarHeight);
  if (g_androidUtilHandler) {
    wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
    evt.SetId(ID_CMD_TRIGGER_RESIZE);
    g_androidUtilHandler->AddPendingEvent(evt);
  }

  return 77;
}
}

void androidOnStop() {
  qDebug() << "onStop";
  wxLogMessage(_T("onStop"));
  if (g_isTerminating) return;

  //  App may be summarily killed after this point due to OOM condition.
  //  So we need to persist some dynamic data.

  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(ID_CMD_PERSIST_DATA);
  if (gFrame && gFrame->GetEventHandler()) {
    g_androidUtilHandler->AddPendingEvent(evt);
  }

  g_running = false;
  g_bSuspended = true;
}

extern "C" {
JNIEXPORT jint JNICALL Java_org_opencpn_OCPNNativeLib_cleanExit(JNIEnv *env,
                                                                jobject obj) {
  qDebug() << "cleanExit";
  wxLogMessage(_T("cleanExit"));

  //  App may be summarily killed after this point due to OOM condition.
  //  So we need to persist some dynamic data.

  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(SCHEDULED_EVENT_CLEAN_EXIT);
  if (gFrame && gFrame->GetEventHandler()) {
    g_androidUtilHandler->AddPendingEvent(evt);
  }

  g_running = false;

  qDebug() << "cleanExit return 98";
  return 98;
}
}

void androidOnStart() {
  qDebug() << "onStart";
  wxLogMessage(_T("onStart"));
  g_bSuspended = false;

  g_running = true;
}

void androidOnPause() {
  qDebug() << "onPause";
  wxLogMessage(_T("onPause"));
  if (g_isTerminating) return;
}

void androidOnResume() {
  qDebug() << "onResume";
  wxLogMessage(_T("onResume"));
  return;

  wxCommandEvent evt0(wxEVT_COMMAND_MENU_SELECTED);
  evt0.SetId(ID_CMD_CLOSE_ALL_DIALOGS);
  if (gFrame && gFrame->GetEventHandler())
    gFrame->GetEventHandler()->AddPendingEvent(evt0);

  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(ID_CMD_INVALIDATE);
  if (gFrame) gFrame->GetEventHandler()->AddPendingEvent(evt);

  //  Check screen orientation is sensible
  int orient = androidGetScreenOrientation();
  qDebug() << "Orient: " << orient;
  if (gFrame && gFrame->GetPrimaryCanvas()) {
    qDebug() << "Size: " << gFrame->GetSize().x << gFrame->GetSize().y;
    qDebug() << "CanvasSize: " << gFrame->GetPrimaryCanvas()->GetSize().x
             << gFrame->GetPrimaryCanvas()->GetSize().y;

    if (gFrame->GetSize().y > gFrame->GetSize().x) {
      qDebug() << "gFrame is Portrait";
      if ((orient == 2) || (orient == 4)) {
        qDebug() << "NEEDS RESIZE";
        GetAndroidDisplaySize();
        wxSize new_size = getAndroidDisplayDimensions();
        qDebug() << "NewSize: " << new_size.x << new_size.y;
        config_size = new_size;

        wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
        evt.SetId(ID_CMD_TRIGGER_RESIZE);
        if (g_androidUtilHandler) g_androidUtilHandler->AddPendingEvent(evt);
      }
    } else {
      qDebug() << "gFrame is Landscape";
      if ((orient == 1) || (orient == 3)) {
        qDebug() << "NEEDS RESIZE";
        GetAndroidDisplaySize();
        wxSize new_size = getAndroidDisplayDimensions();
        qDebug() << "NewSize: " << new_size.x << new_size.y;
        config_size = new_size;

        wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
        evt.SetId(ID_CMD_TRIGGER_RESIZE);
        if (g_androidUtilHandler) g_androidUtilHandler->AddPendingEvent(evt);
      }
    }
  }
}

void androidOnDestroy() {
  qDebug() << "onDestroy";
  wxLogMessage(_T("onDestroy"));
  if (g_isTerminating) return;

  g_running = false;
}

void androidSetGuiScaleFactor(double scale) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SET_GUI_SCALE_FACTOR", "scale", scale));
}

extern "C" {
JNIEXPORT jint JNICALL Java_org_opencpn_OCPNNativeLib_selectChartDisplay(
    JNIEnv *env, jobject obj, int type, int family) {
  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  if (type == CHART_TYPE_CM93COMP) {
    evt.SetId(ID_CMD_SELECT_CHART_TYPE);
    evt.SetExtraLong(CHART_TYPE_CM93COMP);
  } else {
    evt.SetId(ID_CMD_SELECT_CHART_FAMILY);
    evt.SetExtraLong(family);
  }

  if (gFrame) gFrame->GetEventHandler()->AddPendingEvent(evt);

  return 74;
}
}

extern "C" {
JNIEXPORT jint JNICALL Java_org_opencpn_OCPNNativeLib_invokeCmdEventCmdString(
    JNIEnv *env, jobject obj, int cmd_id, jstring s) {
  const char *sparm;
  wxString wx_sparm;
  JNIEnv *jenv;

  if (!java_vm) return 73;

  //  Need a Java environment to decode the string parameter
  if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) {
    // qDebug() << "GetEnv failed.";
  } else {
    sparm = (jenv)->GetStringUTFChars(s, NULL);
    wx_sparm = wxString(sparm, wxConvUTF8);
  }

  // qDebug() << "invokeCmdEventCmdString" << cmd_id << s;

  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(cmd_id);
  evt.SetString(wx_sparm);

  if (gFrame) {
    qDebug() << "add event" << cmd_id << wx_sparm.mbc_str();
    gFrame->GetEventHandler()->AddPendingEvent(evt);
  } else
    qDebug() << "No frame for EventCmdString";

  return 71;
}
}

extern "C" {
JNIEXPORT int JNICALL Java_org_opencpn_OCPNNativeLib_getTLWCount(JNIEnv *env,
                                                                 jobject obj) {
  int ret = 0;
  wxWindowList::compatibility_iterator node = wxTopLevelWindows.GetFirst();
  while (node) {
    wxWindow *win = node->GetData();
    if (win->IsShown() && !dynamic_cast<CanvasOptions *>(win)) ret++;
    node = node->GetNext();
  }
  return ret;
}
}

void setDownloadStatus(int status, std::string url) {
  wxString surl = wxString(url.c_str());
  if (s_bdownloading && surl.IsSameAs(s_requested_url)) {
    //  We simply pass the event on to the core download manager methods,
    //  with parameters crafted to the event
    OCPN_downloadEvent ev(wxEVT_DOWNLOAD_EVENT, 0);

    OCPN_DLCondition dl_condition = OCPN_DL_EVENT_TYPE_UNKNOWN;
    OCPN_DLStatus dl_status = OCPN_DL_UNKNOWN;

    //  Translate Android status values to OCPN
    switch (status) {
      case 16:  // STATUS_FAILED
        dl_condition = OCPN_DL_EVENT_TYPE_END;
        dl_status = OCPN_DL_FAILED;
        break;

      case 8:  // STATUS_SUCCESSFUL
        dl_condition = OCPN_DL_EVENT_TYPE_END;
        dl_status = OCPN_DL_NO_ERROR;
        break;

      case 4:  //  STATUS_PAUSED
      case 2:  //  STATUS_RUNNING
      case 1:  //  STATUS_PENDING
        dl_condition = OCPN_DL_EVENT_TYPE_PROGRESS;
        dl_status = OCPN_DL_NO_ERROR;
    }

    ev.setDLEventCondition(dl_condition);
    ev.setDLEventStatus(dl_status);

    if (s_download_evHandler) {
      //                qDebug() << "Sending event...";
      s_download_evHandler->AddPendingEvent(ev);
    }
  }
}

wxString androidGetAndroidSystemLocale() {
  return AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_LOCALE_STRING"));
}

bool androidGetFullscreen() {
  wxString result =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_FULL_SCREEN"));

  return result == _T("YES");
}

bool androidSetFullscreen(bool bFull) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SET_FULL_SCREEN", "parameter", (int)bFull));

  return true;
}

void androidDisableFullScreen() {
  if (g_bFullscreen) {
    g_bFullscreenSave = true;
    androidSetFullscreen(false);
  }
}

void androidRestoreFullScreen() {
  if (g_bFullscreenSave) {
    g_bFullscreenSave = false;
    androidSetFullscreen(true);
  }
}

int androidGetScreenOrientation() {
  wxString s = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "GET_SCREEN_ORIENTATION"));
  long result = -1;
  s.ToLong(&result);
  return result;
}

void androidLaunchHelpView() {
  qDebug() << "androidLaunchHelpView ";
  wxString val =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "IS_HELP_AVAIL"));

  if (val.IsSameAs(_T("YES"))) {
    wxString result =
        AndroidBridge::GetInstance().Call(MakeCommand(0, "LAUNCH_HELPBOOK"));

  } else {
    wxString msg =
        _("OpenCPN Help is not installed.\nWould you like to install from "
          "Google PlayStore now?");
    if (androidShowSimpleYesNoDialog("OpenCPN", msg.ToStdString()))
      androidInstallPlaystoreHelp();
  }
}

void androidLaunchBrowser(wxString URL) {
  qDebug() << "androidLaunchBrowser";
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "LAUNCH_WEB_VIEW", "sparameter", URL));
}

void androidDisplayTimedToast(wxString message, int timeMillisec) {
  callActivityMethod_ssi("showTimedToast", message, timeMillisec);
}

void androidCancelTimedToast() {
  wxString result =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "CANCEL_TIMED_TOAST"));
}

void androidDisplayToast(wxString message) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SHOW_TOAST", "sparameter", message));
}

void androidEnableRotation(void) {
  AndroidBridge::GetInstance().Call(MakeCommand(0, "ENABLE_ROTATION"));
}

void androidDisableRotation(void) {
  AndroidBridge::GetInstance().Call(MakeCommand(0, "DISABLE_ROTATION"));
}

bool androidShowDisclaimer(wxString title, wxString msg) {
  if (!java_vm) return true;

  if (CheckPendingJNIException()) return false;

  wxString return_string;
  QAndroidJniObject activity = QtAndroid::androidActivity();

  if (!activity.isValid()) {
    qWarning("Failed to get Android activity");
    return "NOK";
  }

#if 0
  QAndroidJniObject activity = QAndroidJniObject::callStaticObjectMethod(
      "org/qtproject/qt5/android/QtNative", "activity",
      "()Landroid/app/Activity;");
  if (CheckPendingJNIException()) return false;

  if (!activity.isValid()) return false;
#endif

  JNIEnv *jenv;

  //  Need a Java environment to decode the resulting string
  if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) return false;

  wxCharBuffer p1b = title.ToUTF8();
  jstring p1 = (jenv)->NewStringUTF(p1b.data());

  // Convert for wxString-UTF8  to jstring-UTF16
  wxWCharBuffer b = msg.wc_str();
  jstring p2 = (jenv)->NewString((jchar *)b.data(), msg.Len() * 2);

  QAndroidJniObject data = activity.callObjectMethod(
      "disclaimerDialog",
      "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;", p1, p2);

  (jenv)->DeleteLocalRef(p1);
  (jenv)->DeleteLocalRef(p2);

  if (CheckPendingJNIException()) return false;

  jstring s = data.object<jstring>();

  if ((jenv)->GetStringLength(s)) {
    const char *ret_string = (jenv)->GetStringUTFChars(s, NULL);
    return_string = wxString(ret_string, wxConvUTF8);
  }

  return (return_string == _T("OK"));
}

int androidShowSimpleOKDialog_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tenative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  std::string action = msg.value("action", "");

  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
  }

  if (eventName == "simpleOKDialogResponse") {
    if (action == "response") {
      // Normal, good result
      std::string response = msg.value("response", "");
      it->second.result = response;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  // Always mark state "done"
  it->second.done.store(true, std::memory_order_release);
  return 0;
}

bool androidShowSimpleOKDialog(std::string title, std::string msg) {
  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidShowSimpleOKDialog_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, "DO_SIMPLE_OK_DIALOG", "title", title, "message", msg));
  if (!jni_result.StartsWith("OK")) return false;  // Java Error

  // Set up the async results polling
  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return false;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return false;
  }

  // Good result
  wxString result = wxString(state.result);

  // ---- cleanup ----
  g_request_state.erase(seq);
  return result.StartsWith("OK");
}

int androidShowSimpleYesNoDialog_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tenative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  std::string action = msg.value("action", "");

  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
  }

  if (eventName == "simpleYesNoDialogResponse") {
    if (action == "response") {
      // Normal, good result
      std::string response = msg.value("response", "");
      it->second.result = response;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  // Always mark state "done"
  it->second.done.store(true, std::memory_order_release);
  return 0;
}

bool androidShowSimpleYesNoDialog(std::string title, std::string msg) {
  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidShowSimpleYesNoDialog_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(MakeCommand(
      seq, "DO_SIMPLE_YESNO_DIALOG", "title", title, "message", msg));
  if (!jni_result.StartsWith("OK")) return false;  // Java Error

  // Set up the async results polling
  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return false;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return false;
  }

  // Good result
  wxString result = wxString(state.result);

  // ---- cleanup ----
  g_request_state.erase(seq);
  return result.StartsWith("Yes");
}

bool androidCheckSAFPermission(wxString docID) {
  if (!java_vm) return true;

  if (CheckPendingJNIException()) return false;

  wxString return_string;
  QAndroidJniObject activity = QAndroidJniObject::callStaticObjectMethod(
      "org/qtproject/qt5/android/QtNative", "activity",
      "()Landroid/app/Activity;");
  if (CheckPendingJNIException()) return false;

  if (!activity.isValid()) return false;

  JNIEnv *jenv;

  //  Need a Java environment to decode the resulting string
  if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) return false;

  wxCharBuffer p1b = docID.ToUTF8();
  jstring p1 = (jenv)->NewStringUTF(p1b.data());

  QAndroidJniObject data = activity.callObjectMethod(
      "CheckSAFPermission", "(Ljava/lang/String;)Ljava/lang/String;", p1);

  (jenv)->DeleteLocalRef(p1);

  if (CheckPendingJNIException()) return false;

  jstring s = data.object<jstring>();

  if ((jenv)->GetStringLength(s)) {
    const char *ret_string = (jenv)->GetStringUTFChars(s, NULL);
    return_string = wxString(ret_string, wxConvUTF8);
  }

  return (return_string == _T("OK"));
}

bool AndroidDoSAFPermissions() {
  if (!java_vm) return true;

  if (CheckPendingJNIException()) return false;

  wxString return_string;
  QAndroidJniObject activity = QAndroidJniObject::callStaticObjectMethod(
      "org/qtproject/qt5/android/QtNative", "activity",
      "()Landroid/app/Activity;");
  if (CheckPendingJNIException()) return false;

  if (!activity.isValid()) return false;

  JNIEnv *jenv;

  //  Need a Java environment to decode the resulting string
  if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) return false;

  QAndroidJniObject data = activity.callObjectMethod("DoSAFPermissionDialog",
                                                     "()Ljava/lang/String;");

  if (CheckPendingJNIException()) return false;
  return true;
  /*
    jstring s = data.object<jstring>();

    if ((jenv)->GetStringLength(s)) {
      const char *ret_string = (jenv)->GetStringUTFChars(s, NULL);
      return_string = wxString(ret_string, wxConvUTF8);
    }

    return (return_string == _T("OK"));
  */
}

void AndroidExportSAF(wxWindow *parent, wxString export_file_name) {
  if (!androidCheckSAFPermission("primary:Documents")) {
    AndroidDoSAFPermissions();
    return;
  }

  // Permission known OK, so...
  // Kick off the Android file chooser activity
  // Target export file has been already relocated to Android cache directory
  // SAF dir chooser dialog result callback copies to selected export location
  wxString path;
  int response =
      g_Platform->DoFileSelectorDialog(parent, &path, _("Export GPX file"),
                                       g_gpx_path, export_file_name, "*.gpx");
}

bool androidInstallPlaystoreHelp() {
  qDebug() << "androidInstallPlaystoreHelp";

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "INSTALL_PLAYSTORE_HELP"));

  return jni_result.StartsWith("OK");
}

int androidGetTZOffsetMins() {
  // Get the TZ offset (from UTC) of the local machine, in minutes.  Includes
  // DST, if applicable
  wxString result =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_TZ_OFFSET"));

  qDebug() << "androidGetTZOffsetMins result: " << result.mb_str();
  long value = 0;
  result.ToLong(&value);
  return (int)value;
}

extern PlatSpec android_plat_spc;

wxString androidGetDeviceInfo() {
  if (!g_deviceInfo.Length()) {
    g_deviceInfo =
        AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_DEVICE_INFO"));
  }

  wxStringTokenizer tkz(g_deviceInfo, _T("\n"));
  while (tkz.HasMoreTokens()) {
    wxString s1 = tkz.GetNextToken();
    if (wxNOT_FOUND != s1.Find(_T("OS API Level"))) {
      int a = s1.Find(_T("{"));
      if (wxNOT_FOUND != a) {
        wxString b = s1.Mid(a + 1, 2);
        memset(android_plat_spc.msdk, 0, sizeof(android_plat_spc.msdk));
        strncpy(android_plat_spc.msdk, b.c_str(), 2);
        g_Android_SDK_Version = atoi(android_plat_spc.msdk);
      }
    }
    if (wxNOT_FOUND != s1.Find(_T("opencpn"))) {
      strcpy(&android_plat_spc.hn[0], s1.c_str());
    }
    if (wxNOT_FOUND !=
        s1.Find(_T("Model (and Product): "))) {  // Model (and Product):
                                                 // LML413DL (cv3_lao_com)
      wxString smp = s1.Mid(21);
      wxString smp1 = smp.BeforeFirst('(');
      g_android_Device_Model = smp1.Trim(false).Trim(true).Truncate(8);
    }

    // Look for some specific device identifiers, for special processing as
    // implemented.

    // (1) Samsung SM-T590 running Android/10{29}
    if (wxNOT_FOUND != s1.Find(_T("SM-T590"))) {
      if (!strncmp(android_plat_spc.msdk, "29",
                   2))  // Assumes API comes before Model/Product.
        g_detect_smt590 = true;
    }
    // (2) Samsung SM-T63x which has physical buttons
    if (wxNOT_FOUND != s1.Find(_T("SM-T638"))) {
      g_detect_SMT63x = true;
    }
    if (wxNOT_FOUND != s1.Find(_T("SM-T636"))) {
      g_detect_SMT63x = true;
    }
  }

  return g_deviceInfo;
}

bool androidIsDirWritable(wxString dir) {
  if (g_Android_SDK_Version < 30)
    return true;
  else {
    // This is theorectically most accurate, but slow to execute
    // wxString result = callActivityMethod_ss("isDirWritable", dir);
    // return (result.IsSameAs("YES"));

    // This is a practical alternative, for things like chart storage
    // qualification.
    return (dir.Contains("org.opencpn.opencpn"));
  }
}

wxString androidGetHomeDir() { return g_androidFilesDir + _T("/"); }

wxString
androidGetPrivateDir()  // Used for logfile, config file, navobj, and the like
{
  if (g_bExternalApp) {
    // should check storage availability
#if 0
/* Checks if external storage is available for read and write */
        public boolean isExternalStorageWritable() {
            String state = Environment.getExternalStorageState();
            if (Environment.MEDIA_MOUNTED.equals(state)) {
                return true;
            }
            return false;
        }

        /* Checks if external storage is available to at least read */
        public boolean isExternalStorageReadable() {
            String state = Environment.getExternalStorageState();
            if (Environment.MEDIA_MOUNTED.equals(state) ||
                Environment.MEDIA_MOUNTED_READ_ONLY.equals(state)) {
                return true;
                }
                return false;
        }
#endif
    return g_androidExtFilesDir;
  }

  // We choose to use the ExtFiles directory always , so that the contents of
  // logfiles, navobjs, etc. may always be accessible by simple Android File
  // Explorers...
  return g_androidExtFilesDir;
}

wxString androidGetSharedDir()  // Used for assets like uidata, s57data, etc
{
  //    if(g_bExternalApp){
  //        if(g_androidExtFilesDir.Length())
  //            return g_androidExtFilesDir + _T("/");
  //    }

  return g_androidExtFilesDir + _T("/");
}

wxString
androidGetCacheDir()  // Used for raster_texture_cache, mmsitoname.csv, etc
{
  //    if(g_bExternalApp){
  //        if(g_androidExtCacheDir.Length())
  //            return g_androidExtCacheDir;
  //    }

  return g_androidExtCacheDir;
}

// Android notes:
/* Note: don't be confused by the word "external" here.
 * This directory can better be thought as media/shared storage.
 * It is a filesystem that can hold a relatively large amount of data
 * and that is shared across all applications (does not enforce permissions).
 * Traditionally this is an SD card, but it may also be implemented as
 * built-in storage in a device that is distinct from the protected internal
 * storage and can be mounted as a filesystem on a computer.
 */

wxString androidGetExtStorageDir()  // Used for Chart storage, typically
{
  if (g_Android_SDK_Version >= 29)
    return g_androidExtFilesDir;  // Scoped storage model
  else
    return g_androidExtStorageDir;
}

extern void androidSetRouteAnnunciator(bool active) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SET_ROUTE_ACTIVE", "parameter", (int)active));
}

extern void androidSetFollowTool(int state, bool forceUpdate) {
  if ((g_follow_state != state) || forceUpdate)
    AndroidBridge::GetInstance().Call(
        MakeCommand(0, "SET_FOLLOW_ICON_STATE", "icon_state", state));

  g_follow_state = state;
}

extern void androidSetTrackTool(bool bactive) {
  if (g_track_active != bactive) {
    int val = 0;
    if (bactive) val = 1;
    AndroidBridge::GetInstance().Call(
        MakeCommand(0, "SET_TRACKING_ICON_STATE", "icon_state", val));
  }

  g_track_active = bactive;
}

void androidSetChartTypeMaskSel(int mask, wxString &indicator) {
  int sel = 0;
  if (wxNOT_FOUND != indicator.Find(_T("raster")))
    sel = 1;
  else if (wxNOT_FOUND != indicator.Find(_T("vector")))
    sel = 2;
  else if (wxNOT_FOUND != indicator.Find(_T("cm93")))
    sel = 4;

  if ((g_mask != mask) || (g_sel != sel)) {
    //        qDebug() << "androidSetChartTypeMaskSel" << mask << sel;

    // TODO Implement this
    // callActivityMethod_iis("configureNavSpinnerTS", mask, sel);
    g_mask = mask;
    g_sel = sel;
  }
}

void androidEnableBackButton(bool benable) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "ENABLE_BACK_BUTTON", "parameter", (int)benable));
  g_backEnabled = benable;
}

void androidEnableBackButtonCheck(bool benable) {
  if (g_backEnabled != benable) androidEnableBackButton(benable);
}

void androidEnableOptionItems(bool benable) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "ENABLE_ACTIONBAR", "parameter", (int)benable));
}

void androidLastCall(void) {
  CheckMigrateCharts();
  DoImportGPX();

  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "LAST_CALL_INIT", "parameter", 0));
}

bool androidGetMemoryStatus(int *mem_total, int *mem_used) {
  //  On android, We arbitrarily declare that we have used 50% of available
  //  memory.
  if (mem_total) *mem_total = s_androidMemTotal * 1024;
  if (mem_used) *mem_used = s_androidMemUsed * 1024;
  return true;
}

double GetAndroidDisplaySize() {
  double ret = 71.;  // sane default
  wxString return_string =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_DISPLAY_METRICS"));

  //  Return string may have commas instead of periods, if using Euro locale
  //  We just fix it here...
  return_string.Replace(_T(","), _T("."));

  wxSize screen_size = wxSize(1, 2);

  if (QApplication::desktop()) {  // Desktop might not yet be initialized
    screen_size = ::wxGetDisplaySize();
  }

  wxString msg;

  // int ssx, ssy;
  //::wxDisplaySize(&ssx, &ssy);
  // msg.Printf(_T("wxDisplaySize(): %d %d"), ssx, ssy);
  // wxLogMessage(msg);

  double density = 1.0;
  long androidWidth = 2;
  long androidHeight = 1;
  long androidDmWidth = 2;
  long androidDmHeight = 1;
  long abh = 1;

  wxStringTokenizer tk(return_string, _T(";"));
  if (tk.HasMoreTokens()) {
    wxString token = tk.GetNextToken();  // xdpi
    token = tk.GetNextToken();           // density

    token.ToDouble(&density);

    token = tk.GetNextToken();  // ldpi

    token = tk.GetNextToken();  // width
    token.ToLong(&androidWidth);
    token = tk.GetNextToken();  // height - statusBarHeight
    token = tk.GetNextToken();  // width
    token = tk.GetNextToken();  // height
    token.ToLong(&androidHeight);

    token = tk.GetNextToken();  // dm.widthPixels
    token.ToLong(&androidDmWidth);
    token = tk.GetNextToken();  // dm.heightPixels
    token.ToLong(&androidDmHeight);

    token = tk.GetNextToken();  // actionBarHeight
    token.ToLong(&abh);
  }

  double ldpi = 160. * density;
  if (ldpi < 160) ldpi = 160.;

  // Find the max dimension among all possibilities
  //   double maxDim = wxMax(screen_size.x, screen_size.y);
  //   maxDim = wxMax(maxDim, androidHeight);
  //   maxDim = wxMax(maxDim, androidWidth);

  double maxDim = screen_size.x;
  maxDim = wxMax(maxDim, androidWidth);

  ret = (maxDim / ldpi) * 25.4;

  if (ret < 50) {  // 2 inches wide is too small....
    double ret_bad = ret;
    ret = 100;
    msg.Printf(
        _T("WARNING: Android Auto Display Size OVERRIDE_TOO_SMALL: %g  ")
        _T("ldpi: ")
        _T("%g  density: %g correctedsize: %g "),
        ret_bad, ldpi, density, ret);
  } else if (ret > 400) {  // Too large
    double ret_bad = ret;
    ret = 400;
    msg.Printf(
        _T("WARNING: Android Auto Display Size OVERRIDE_TOO_LARGE: %g  ")
        _T("ldpi: ")
        _T("%g  density: %g corrected size: %g"),
        ret_bad, ldpi, density, ret);
  } else {
    msg.Printf(
        _T("Android Auto Display Size (mm, est.): %g   ldpi: %g  density: ")
        _T("%g"),
        ret, ldpi, density);
  }

  //  Save some items as global statics for convenience
  g_androidDPmm = ldpi / 25.4;
  g_androidDensity = density;
  g_ActionBarHeight = wxMax(abh, 50);

  return ret;
}

int getAndroidActionBarHeight() { return g_ActionBarHeight; }

double getAndroidDPmm() {
  if (g_androidDPmm > 0.01) return g_androidDPmm;

  // Returns an estimate based on the pixel density reported
  GetAndroidDisplaySize();

  // User override?
  if (g_config_display_size_manual && (g_config_display_size_mm[0] > 0)) {
    double maxDim = wxMax(::wxGetDisplaySize().x, ::wxGetDisplaySize().y);
    double size_mm = g_config_display_size_mm[0];
    size_mm = wxMax(size_mm, 50);
    size_mm = wxMin(size_mm, 400);
    double ret = maxDim / size_mm;
    // qDebug() << "getAndroidDPmm override" << maxDim << size_mm <<
    // g_config_display_size_mm;

    return ret;
  }

  if (g_androidDPmm > 0.01)
    return g_androidDPmm;
  else
    return 160. / 25.4;
}

double getAndroidDisplayDensity() {
  if (g_androidDensity < 0.01) {
    GetAndroidDisplaySize();
  }

  //    qDebug() << "g_androidDensity" << g_androidDensity;

  if (g_androidDensity > 0.01)
    return g_androidDensity;
  else
    return 1.0;
}

wxSize getAndroidDisplayDimensions(void) {
  wxSize sz_ret = ::wxGetDisplaySize();  // default, probably reasonable, but
                                         // maybe not accurate
  wxString return_string =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_DISPLAY_METRICS"));

  wxStringTokenizer tk(return_string, _T(";"));
  if (tk.HasMoreTokens()) {
    wxSize sz_calc = sz_ret;

    wxString token = tk.GetNextToken();  // xdpi
    token = tk.GetNextToken();           // density
    token = tk.GetNextToken();           // densityDPI

    int qtv_x = 400;
    token = tk.GetNextToken();
    long aq = 1000;
    if (token.ToLong(&aq)) qtv_x = aq;

    int qtv_y = 400;
    token = tk.GetNextToken();
    long bq = 1000;
    if (token.ToLong(&bq)) qtv_y = bq;

    token = tk.GetNextToken();
    long a = 1000;
    if (token.ToLong(&a)) sz_calc.x = a;

    token = tk.GetNextToken();
    long b = 1000;
    if (token.ToLong(&b)) sz_calc.y = b;

    token = tk.GetNextToken();
    token = tk.GetNextToken();

    token = tk.GetNextToken();  //  ActionBar height, etc
    token = tk.GetNextToken();
    token = tk.GetNextToken();

    token = tk.GetNextToken();  // insets left

    int insets_right = 0;
    token = tk.GetNextToken();
    long cr = 100;
    if (token.ToLong(&cr)) insets_right = cr;

    int insets_top = 0;
    token = tk.GetNextToken();
    long c = 100;
    if (token.ToLong(&c)) insets_top = c;

    int insets_bottom = 0;
    token = tk.GetNextToken();
    long d = 100;
    if (token.ToLong(&d)) insets_bottom = d;

    // sz_calc.y = 1906; //pixel8
    // sz_calc.y = 2076; //Samsung

    // In edge-to-edge mode, qtView extends behind the Android navigation bar.
    // The navigation-bar inset is therefore part of qtView's measured height,
    // but is not usable by the wx application frame.
    sz_calc.y = qtv_y - insets_bottom;
    sz_calc.x = qtv_x - insets_right;
    sz_ret = sz_calc;
  }

  // qDebug() << "getAndroidDisplayDimensions" << sz_ret.x << sz_ret.y;
  return sz_ret;
}

void androidConfirmSizeCorrection() {
  //  There is some confusion about the ActionBar size during configuration
  //  changes. We need to confirm the calculated display size, and fix it if
  //  necessary. This happens during staged resize events

  wxLogMessage(_T("androidConfirmSizeCorrection"));
  wxSize targetSize = getAndroidDisplayDimensions();
  qDebug() << "Confirming" << targetSize.y << config_size.y;
  if (config_size != targetSize) {
    qDebug() << "Correcting";
    // gFrame->SetSize(targetSize);
    config_size = targetSize;
  }
}

void androidForceFullRepaint(bool b_skipConfirm) {
  wxLogMessage(_T("androidForceFullRepaint"));
  wxSize targetSize = getAndroidDisplayDimensions();
  wxSize tempSize = targetSize;
  tempSize.y--;
  gFrame->SetSize(tempSize);

  GetAndroidDisplaySize();

  wxSize new_size = getAndroidDisplayDimensions();
  config_size = new_size;

  g_androidUtilHandler->m_bskipConfirm = b_skipConfirm;

  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(ID_CMD_TRIGGER_RESIZE);
  if (gFrame && gFrame->GetEventHandler()) {
    g_androidUtilHandler->AddPendingEvent(evt);
  }
}

void androidShowBusyIcon() {
  if (b_androidBusyShown) return;
  qDebug() << "ShowBusy";
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SHOW_BUSY_ICON", "enable", TRUE));
  b_androidBusyShown = true;
}

void androidHideBusyIcon() {
  if (!b_androidBusyShown) return;
  qDebug() << "HideBusy";
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SHOW_BUSY_ICON", "enable", FALSE));
  b_androidBusyShown = false;
}

int androidGetVersionCode() {
  wxString return_string =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_VERSION_CODE"));

  long rv = 0;
  return_string.ToLong(&rv);
  return rv;
}

wxString androidGetVersionName() {
  wxString return_string =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_VERSION_NAME"));

  return return_string;
}

//---------------------------------------------------------------
//      GPS Device Support
//---------------------------------------------------------------
bool androidDeviceHasGPS() {
  wxString query = androidGPSService(GPS_PROVIDER_AVAILABLE);
  wxLogMessage(query);

  bool result = query.Upper().IsSameAs(_T("YES"));
  if (result) {
    // qDebug() << "Android Device has internal GPS";
    wxLogMessage(_T("Android Device has internal GPS"));
  } else {
    // qDebug() << "Android Device has NO internal GPS";
    wxLogMessage(_T("Android Device has NO internal GPS"));
  }
  return result;
}

bool androidStartGPS(wxEvtHandler *consumer) {
  s_pAndroidGPSIntMessageConsumer = consumer;

  // qDebug() << "androidStartNMEA";
  wxString s;

  s = androidGPSService(GPS_ON);
  wxLogMessage(s);
  if (s.Upper().Find(_T("DISABLED")) != wxNOT_FOUND) {
    OCPNMessageBox(
        NULL, _("Your android device has an internal GPS, but it is disabled.\n\
                       Please visit android Settings/Location dialog to enable GPS"),
        _T("OpenCPN"), wxOK);

    androidStopGPS();
    return false;
  } else
    bGPSEnabled = true;

  return true;
}

bool androidStopGPS() {
  s_pAndroidGPSIntMessageConsumer = NULL;

  wxString s = androidGPSService(GPS_OFF);

  bGPSEnabled = false;

  return true;
}

wxString androidGetLocalizedDateTime(const DateTimeFormatOptions &options,
                                     wxDateTime time) {
  wxDateTime t(time);
  wxString effective_time_zone = options.time_zone;
  if (effective_time_zone == wxEmptyString) {
    effective_time_zone = ::g_datetime_format;
  }
  if (effective_time_zone == wxEmptyString) {
    effective_time_zone = "UTC";
  }

  wxString tzName;
  if (effective_time_zone == "Local Time") {
    wxDateTime now = wxDateTime::Now();
    if ((now == (now.ToGMT())) &&
        t.IsDST())  // bug in wxWingets 3.0 for UTC meridien ?
      t.Add(wxTimeSpan(1, 0, 0, 0));
    if (options.show_timezone) {
      tzName = _("LOC");
    }
  } else if (effective_time_zone == "LMT") {
    // Local mean solar time at the current location.
    t.MakeUTC();
    tzName = _("LMT");
    if (std::isnan(options.longitude)) {
      t = wxInvalidDateTime;
    } else {
      t.Add(wxTimeSpan(0, 0, wxLongLong(options.longitude * 3600. / 15.)));
    }
  } else {
    // UTC, or fallback to UTC if the timezone is not recognized.
    t.MakeUTC();
    tzName = _("UTC");
  }

  // If $ARCH is ARMHF, we cannot reliably use "long" over the JNI bridge
  // So use "int", and live with it until 2038 rolls around.
  int epoch_seconds = (int)t.GetTicks();

  wxString format = options.format_string;
  wxString formattedDate;

  wxStringTokenizer tk(format, "$");
  while (tk.HasMoreTokens()) {
    wxString token = tk.GetNextToken();
    if (token.Length()) {
      token.Trim();
      std::string sformat = "$" + token.ToStdString();

      wxString partial_result = AndroidBridge::GetInstance().Call(
          MakeCommand(0, "GET_LOCALIZED_DATE_TIME", "format", sformat, "epoch",
                      epoch_seconds));

      if (partial_result.Length()) {
        if (!formattedDate.IsEmpty()) formattedDate += "  ";
        formattedDate += partial_result;
      }
    }
  }

  if (options.show_timezone) {
    return formattedDate + " " + tzName;
  } else {
    return formattedDate;
  }
}

wxString androidGPSService(int parm) {
  wxString query_result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "QUERY_GPS_SERVICE", "query_code", parm));
  return query_result;
}

bool androidDeviceHasBlueTooth() {
  wxString query =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "DEVICE_HAS_BLUETOOTH"));
  bool result = query.Upper().IsSameAs(_T("YES"));

  if (result) {
    // qDebug() << "Android Device has internal Bluetooth";
    wxLogMessage(_T("Android Device has internal Bluetooth"));
  } else {
    // qDebug() << "Android Device has NO internal Bluetooth";
    wxLogMessage(_T("Android Device has NO internal Bluetooth"));
  }

  return result;
}

bool androidStartBluetoothScan() {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "START_BT_SCAN", "parameter", 0));
  return true;
}

bool androidStopBluetoothScan() {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "STOP_BT_SCAN", "parameter", 0));
  return true;
}

bool androidStartBT(wxEvtHandler *consumer, wxString mac_address) {
  s_pAndroidBTNMEAMessageConsumer = consumer;

  if (mac_address.Find(':') ==
      wxNOT_FOUND)  //  does not look like a mac address
    return false;

  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "START_BT_SERVICE", "sparameter", mac_address));

  return true;
}

bool androidStopBT() {
  // qDebug() << "androidStopBT";

  s_pAndroidBTNMEAMessageConsumer = NULL;

  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "STOP_BT_SERVICE", "parameter", 0));
  return true;
}

wxArrayString androidGetBluetoothScanResults() {
  wxArrayString ret_array;

  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "GET_BT_SCAN_RESULT", "parameter", 0));

  wxStringTokenizer tk(result, _T(";"));
  while (tk.HasMoreTokens()) {
    wxString token = tk.GetNextToken();
    ret_array.Add(token);
  }

  if (!ret_array.GetCount()) ret_array.Add(_("Nothing found"));

  return ret_array;
}

bool androidSendBTMessage(wxString &payload) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SEND_BT_MESSAGE", "sparameter", payload));
  return true;
}

bool androidCheckOnline() {
  wxString val =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "IS_NET_AVAIL"));
  return val.IsSameAs(_T("YES"));
}

wxArrayString *androidGetSerialPortsArray(void) {
  wxArrayString *pret_array = new wxArrayString;

  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SCAN_SERIAL_PORTS", "parameter", 0));

  wxStringTokenizer tk(result, _T(";"));
  while (tk.HasMoreTokens()) {
    wxString token = tk.GetNextToken();
    pret_array->Add(token);
  }
  return pret_array;
}

bool androidStartUSBSerial(wxString &portname, wxString baudRate,
                           SendMsgFunc send_msg_func) {
  wxString result = AndroidBridge::GetInstance().Call(MakeCommand(
      0, "START_SERIAL_PORT", "portname", portname, "baudrate", baudRate));

  s_send_msg_func = send_msg_func;

  return true;
}

bool androidStopUSBSerial(wxString &portname) {
  s_send_msg_func = nullptr;

  //  If app is closing down, the USB serial ports will go away automatically.
  //  So no need here.
  //  In fact, stopSerialPort() causes an occasional error when closing app.
  //  Dunno why, difficult to debug.
  if (!b_inCloseWindow) {
    AndroidBridge::GetInstance().Call(
        MakeCommand(0, "STOP_SERIAL_PORT", "sparameter", portname));
  }

  return true;
}

bool androidWriteSerial(wxString &portname, wxString &message) {
  wxString result = AndroidBridge::GetInstance().Call(MakeCommand(
      0, "WRITE_SERIAL_PORT", "portname", portname, "message", message));

  return true;
}

#include <atomic>
#include <string>
#include <functional>
#include <thread>

#include <wx/event.h>

#include <QtAndroidExtras/QAndroidJniObject>
#include <QtAndroidExtras/QAndroidJniEnvironment>

std::atomic<bool> AndroidFileDialog::g_done(false);
std::string AndroidFileDialog::g_result;

// Synchronous wxWidgets-style file dialog
std::string AndroidFileDialog::Show(const std::string &startDir,
                                    bool allowCreate = true) {
  g_done = false;
  g_result.clear();

  // Call Java dialog (Java handles runOnUiThread internally)
  showDialogJNI(startDir, allowCreate);

  // Spin loop to emulate synchronous dialog
  auto start = std::chrono::steady_clock::now();
  while (!g_done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60))
      break;
    wxYield();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!g_done.load()) return "cancel";

  return g_result;
}

void AndroidFileDialog::CallbackFromJava(const std::string &path) {
  g_result = path;
  g_done.store(true, std::memory_order_release);
}

void AndroidFileDialog::showDialogJNI(const std::string &startDir,
                                      bool allowCreate) {
  QAndroidJniEnvironment env;

  // Obtain Qt Android Activity
  QAndroidJniObject activity = QAndroidJniObject::callStaticObjectMethod(
      "org/qtproject/qt5/android/QtNative", "activity",
      "()Landroid/app/Activity;");

  if (!activity.isValid()) return;

  // --- Hide keyboard (prevents IME finishComposingText deadlock) ---

  QAndroidJniObject serviceName = QAndroidJniObject::getStaticObjectField(
      "android/content/Context", "INPUT_METHOD_SERVICE", "Ljava/lang/String;");

  QAndroidJniObject imm = activity.callObjectMethod(
      "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
      serviceName.object<jstring>());

  if (imm.isValid()) {
    QAndroidJniObject window =
        activity.callObjectMethod("getWindow", "()Landroid/view/Window;");

    QAndroidJniObject decor =
        window.callObjectMethod("getDecorView", "()Landroid/view/View;");

    QAndroidJniObject token =
        decor.callObjectMethod("getWindowToken", "()Landroid/os/IBinder;");

    imm.callMethod<jboolean>("hideSoftInputFromWindow",
                             "(Landroid/os/IBinder;I)Z",
                             token.object<jobject>(), 0);
  }

  // --- Create callback proxy ---
  QAndroidJniObject callback("org/opencpn/FileDialogCallbackProxy", "()V");

  QAndroidJniObject jStartDir =
      QAndroidJniObject::fromString(QString::fromStdString(startDir));

  // --- Call Java dialog ---
  QAndroidJniObject::callStaticMethod<void>(
      "org/opencpn/OCPNFileDialog", "showFileDialog",
      "(Landroid/app/Activity;Ljava/lang/String;Lorg/opencpn/"
      "OCPNFileDialog$Callback;Z)V",
      activity.object<jobject>(), jStartDir.object<jstring>(),
      callback.object<jobject>(), allowCreate ? JNI_TRUE : JNI_FALSE);

  if (env->ExceptionCheck()) {
    env->ExceptionDescribe();
    env->ExceptionClear();
  }
}

//  TODO  Kill this.
extern "C" JNIEXPORT void JNICALL
Java_org_opencpn_FileDialogCallbackProxy_nativeFileDialogFinished(
    JNIEnv *env, jclass, jstring jPath) {
  const char *pathChars = env->GetStringUTFChars(jPath, nullptr);
  std::string path(pathChars);
  env->ReleaseStringUTFChars(jPath, pathChars);

  AndroidFileDialog::CallbackFromJava(path);
}

/*
<<<<<<< HEAD
int androidFileChooser(wxString *result, const wxString &initDir,
                       const wxString &title, const wxString &suggestion,
                       const wxString &wildcard, bool dirOnly, bool addFile) {
  // Inspect the specified initial directory to determine if a local
  // "sandbox" file chooser may be used.
  //  If not "sandboxed", use Java side SAF chooser.
  if (initDir.StartsWith("/storage/emulated") && initDir.Contains("opencpn")) {
    std::string file = AndroidFileDialog::Show(initDir.ToStdString(), dirOnly);
    if (file == "cancel") {
      return wxID_CANCEL;
    } else {
      wxString sfile(file.c_str());
      *result = sfile.AfterFirst(':');
      return wxID_OK;
    }
  } else {
    if (g_androidUtilHandler) {
      wxString activityResult;
      activityResult = callActivityMethod_s4s("FileChooserDialog", initDir,
                                              title, suggestion, wildcard);

      if (activityResult == _T("OK")) {
        return wxID_OK;
      } else if (activityResult == "cancel:") {
        return wxID_CANCEL;
      } else {
        *result = activityResult.AfterFirst(':');
        return wxID_OK;
      }
    }
=======
 */
///////////////////////////////////////////////////////////////////////////////
int androidDomainSelect_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tentative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  std::string action = msg.value("action", "");

  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
  }

  if (eventName == "fileDomainSelected") {
    if (action == "select") {
      // Normal, good result
      std::string domain = msg.value("domain", "");
      it->second.result = domain;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  // Always mark state "done"
  it->second.done.store(true, std::memory_order_release);
  return 0;
}

wxString androidFileDomainChooser(bool b_import) {
  std::string dialog_cmd = "FILE_DOMAIN_CHOOSER";

  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidDomainSelect_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, "FILE_DOMAIN_CHOOSER", "IO_mode", b_import));
  if (!jni_result.StartsWith("OK")) return "CANCEL";  // Java Error

  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return "CANCEL";
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return "CANCEL";
  }

  // Good result
  wxString result = wxString(state.result);

  // ---- cleanup ----
  g_request_state.erase(seq);
  return result;
}

//////////////////////////////////////////////////////////////////////////////
int androidPrivateFileSelect_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tenative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  std::string action = msg.value("action", "");

  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
  }

  if (eventName == "privateDirSelected") {
    if (action == "select") {
      // Normal, good result
      std::string file_name = msg.value("dirName", "");
      it->second.result = file_name;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  if (eventName == "privateFileSelected") {
    if (action == "select") {
      // Normal, good result
      std::string file_name = msg.value("fileName", "");
      it->second.result = file_name;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  // Always mark state "done"
  it->second.done.store(true, std::memory_order_release);
  return 0;
}

int androidFileChooser(wxString *result, const wxString &initDir,
                       const wxString &title, const wxString &suggestion,
                       const wxString &wildcard, bool dirOnly, bool addFile) {
  std::string dialog_mode = "PRIVATE_DIR_CHOOSER_ASYNC";
  std::string add_mode = "false";
  if (!dirOnly) {
    dialog_mode = "PRIVATE_FILE_CHOOSER_ASYNC";
    add_mode = "false";
    if (addFile) add_mode = "true";
  }
  // TODO What about GPX export to system directory?

  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidPrivateFileSelect_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, dialog_mode, "initialDir", initDir.ToStdString(),
                  "title", title.ToStdString(), "addFile", add_mode));
  if (!jni_result.StartsWith("OK")) return wxID_CANCEL;  // Java Error

  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Good result
  *result = wxString(state.result);

  // ---- cleanup ----
  g_request_state.erase(seq);
  return wxID_OK;
}

/////////////////////////////////////////
int androidFileChooserPrivate(wxString &result_file, const wxString &initDir,
                              const wxString &title, const wxString &suggestion,
                              const wxString &wildcard) {
  // Prepare the callback redirector and add to map
  int androidFileChooserPrivate_callback(int seq, const std::string msg_text);
  std::function<int(int, const std::string)> callback_func =
      androidFileChooserPrivate_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, "PRIVATE_FILE_CHOOSER_ASYNC", "initialDir",
                  "/storage/emulated/0/android/data/org.opencpn.opencpn/files",
                  "title", title.ToStdString(), "addFile", "false"));
  if (!jni_result.StartsWith("OK")) return wxID_CANCEL;  // Java Error

  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Simply return the result
  result_file = state.result;
  return wxID_OK;
  /*
    // Import the file to cache
    wxString target_file(state.result);
    g_request_state.erase(seq);

    if (::wxFileExists(target_file)) {
      wxArrayString file_array;
      file_array.Add(target_file);
      ImportFileArray(file_array, g_android_import_islayer,
                      g_android_import_ispersistent, "");
      return wxID_OK;
    }
  */
  return wxID_CANCEL;
}

int androidFileChooserPrivate_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tentative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  std::string action = msg.value("action", "");

  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
  }

  if (eventName == "privateFileSelected") {
    if (action == "select") {
      // Normal, good result
      std::string file_name = msg.value("fileName", "");
      it->second.result = file_name;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  // Always mark state "done"
  it->second.done.store(true, std::memory_order_release);
  return 0;
}
////////////////////////////////////////////

//^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
int androidFileChooserSystem(wxString &result_file, const wxString &initDir,
                             const wxString &title, const wxString &suggestion,
                             const wxString &wildcard) {
  if (!g_androidUtilHandler) return wxID_CANCEL;

  //  Validate access to SAF
  int seq = g_android_sequence++;

  if (!ValidateSAFPermissions(seq)) {
    // TODO On call back, Post a message on screen "Permissionss approved
    return wxID_OK;
  }

  // Prepare the callback redirector and add to map
  seq = g_android_sequence++;

  int androidFileChooserSystem_callback(int, const std::string msg_text);
  std::function<int(int, const std::string)> callback_func =
      androidFileChooserSystem_callback;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  AndroidBridge::GetInstance().Call(
      MakeCommand(seq, "FILE_CHOOSER_SAF", "initialDir", "", "title",
                  title.ToStdString(), "suggestion", suggestion.ToStdString(),
                  "wildcard", wildcard.ToStdString()));

  //  Wait for callback
  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Simply return the result
  result_file = state.result;
  g_request_state.erase(seq);
  return wxID_OK;
}

int androidFileChooserSystem_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tentative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
    // Always mark state "done"
    it->second.done.store(true, std::memory_order_release);
    return -1;
  }

  if (eventName == "safFileOpenCancelled") {
    // Always mark state "done"
    it->second.done.store(true, std::memory_order_release);
    return 0;
  }

  if (eventName == "safFileOpenSelected") {
    std::string uri = msg.value("uri", "");
    if (!uri.length()) {
      // Always mark state "done"
      it->second.done.store(true, std::memory_order_release);
      return 0;
    }

    wxString destination_file = androidGetCacheDir();
    destination_file += wxFileName::GetPathSeparator();
    destination_file += msg.value("filename", "");

    AndroidSecureCopyFile(wxString(uri), destination_file);
    it->second.result = destination_file;
    it->second.status.store(true, std::memory_order_release);

    // Always mark state "done"
    it->second.done.store(true, std::memory_order_release);

    return 0;
  }

  return -1;
}

//^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

//  Meant to be called from plugins to allow read and limited write access to
//  System or sandbox files, using identical plugin API  (e.g. VDR_pi playback)
int androidFileChooserDomain(wxString *pfile_spec, wxString Title,
                             wxString initDir, wxString suggestedName,
                             wxString wildcard) {
  wxString file_domain = androidFileDomainChooser(true);

  if (file_domain.StartsWith("Cancel")) return wxID_CANCEL;
  if (file_domain.StartsWith("System")) {
    wxString chosen_file;
    int result = androidFileChooserSystem(chosen_file, initDir, Title,
                                          suggestedName, wildcard);
    if (result == wxID_OK && pfile_spec) *pfile_spec = chosen_file;
    return result;
  } else {
    wxString chosen_file;
    int result = androidFileChooserPrivate(chosen_file, initDir, Title,
                                           suggestedName, wildcard);
    if (result == wxID_OK && pfile_spec) *pfile_spec = chosen_file;
    return result;
  }

  return wxID_CANCEL;
}

int androidExportGPX(const wxString &initDir, const wxString &title,
                     wxString &fileGPX) {
  if (!g_androidUtilHandler) return wxID_CANCEL;

  wxString export_domain = androidFileDomainChooser(false);

  if (export_domain.StartsWith("Cancel")) return wxID_CANCEL;
  if (export_domain.StartsWith("System")) {
    return androidExportGPXSystem(initDir, title, fileGPX);
  } else {
    return androidExportGPXPrivate(initDir, title, fileGPX);
    //>>>>>>> aqt515
  }
  return wxID_CANCEL;
}

int androidExportGPXPrivate(const wxString &initDir, const wxString &title,
                            wxString &fileGPX) {
  std::string dialog_mode = "PRIVATE_DIR_CHOOSER_ASYNC";
  std::string add_mode = "true";

  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidPrivateFileSelect_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  // Show file name in tatle bar.
  wxFileName fn(fileGPX);
  wxString title_plus = title;
  title_plus += wxString(": ");
  title_plus += fn.GetFullName();

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, dialog_mode, "initialDir",
                  "/storage/emulated/0/android/data/org.opencpn.opencpn/files",
                  "title", title_plus.ToStdString(), "addFile", add_mode));
  if (!jni_result.StartsWith("OK")) return wxID_CANCEL;  // Java Error

  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Good result
  wxString output_dir = wxString(state.result);
  // Copy the file, known safe locations
  if (wxDirExists(output_dir)) {
    wxFileName fn(fileGPX);
    AndroidSecureCopyFile(fileGPX, output_dir + "/" + fn.GetFullName());
  }

  // ---- cleanup ----
  g_request_state.erase(seq);
  return wxID_OK;
}

int androidExportGPXSystem(const wxString &initDir, const wxString &title,
                           wxString &fileGPX) {
  if (!g_androidUtilHandler) return wxID_CANCEL;

  //  Validate access to SAF
  int seq = g_android_sequence++;

  if (!ValidateSAFPermissions(seq)) {
    // TODO On call back, Post a message on screen "Permissionss approved
    return wxID_OK;
  }

  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidExportGPXSystem_callback;
  seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxFileName fn(fileGPX);

  wxString jni_result = AndroidBridge::GetInstance().Call(MakeCommand(
      seq, "FILE_SAVE_AS_SAF", "initialDir", initDir.ToStdString(), "title",
      title.ToStdString(), "suggestion", fn.GetFullName().ToStdString()));
  if (!jni_result.StartsWith("OK")) return wxID_CANCEL;  // Java Error

  //  No need to spin waiting on callback.
  //  Operation is finished by androidExportGPXSystem_callback()

  // ---- cleanup ----
  g_request_state.erase(seq);
  return wxID_OK;
}

int androidExportGPXSystem_callback(int seq, const std::string msg_text) {
  //  The upstream function that initiated this callback does not wait
  //  for completion
  //  So just perform the operation quietly.

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
    return -1;
  }

  if (eventName == "safFileCreateCancelled") {
    return 0;
  }

  if (eventName == "safFileCreateSelected") {
    std::string uri = msg.value("uri", "");
    if (!uri.length()) {
      return 0;
    }

    // GPX file has been created upstream in cache directory
    wxString source_file = androidGetCacheDir();
    source_file += wxFileName::GetPathSeparator();
    source_file += msg.value("filename", "");

    AndroidSecureCopyFile(source_file, wxString(uri));

    // Delete the cache copy
    wxRemoveFile(source_file);
    return 0;
  }

  return -1;
}

int androidImportGPX(const wxString &initDir, const wxString &title,
                     const wxString &suggestion, const wxString &wildcard) {
  if (!g_androidUtilHandler) return wxID_CANCEL;

  wxString import_domain = androidFileDomainChooser(true);

  if (import_domain.StartsWith("Cancel")) return wxID_CANCEL;
  if (import_domain.StartsWith("System")) {
    return androidImportGPXSystem(initDir, title, suggestion, wildcard);
  } else {
    return androidImportGPXPrivate(initDir, title, suggestion, wildcard);
  }

  return wxID_CANCEL;
}

int androidImportGPXPrivate(const wxString &initDir, const wxString &title,
                            const wxString &suggestion,
                            const wxString &wildcard) {
  // Prepare the callback redirector and add to map
  std::function<int(int, const std::string)> callback_func =
      androidImportGPXPrivate_callback;
  int seq = g_android_sequence++;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, "PRIVATE_FILE_CHOOSER_ASYNC", "initialDir",
                  "/storage/emulated/0/android/data/org.opencpn.opencpn/files",
                  "title", title.ToStdString(), "addFile", "false"));
  if (!jni_result.StartsWith("OK")) return wxID_CANCEL;  // Java Error

  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Import the file
  wxString target_file(state.result);
  g_request_state.erase(seq);

  if (::wxFileExists(target_file)) {
    wxArrayString file_array;
    file_array.Add(target_file);
    ImportFileArray(file_array, g_android_import_islayer,
                    g_android_import_ispersistent, "");
    return wxID_OK;
  }
  return wxID_CANCEL;
}

int androidImportGPXPrivate_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  // Tentative action is "cancel"
  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  std::string action = msg.value("action", "");

  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
    // Always mark state "done"
    it->second.done.store(true, std::memory_order_release);
    return 0;
  }

  if (eventName == "privateFileSelected") {
    if (action == "select") {
      // Normal, good result
      std::string file_name = msg.value("fileName", "");
      it->second.result = file_name;
      it->second.status.store(true, std::memory_order_release);
    }
  }

  // Always mark state "done"
  it->second.done.store(true, std::memory_order_release);
  return 0;
}

int androidImportGPXSystem(const wxString &initDir, const wxString &title,
                           const wxString &suggestion,
                           const wxString &wildcard) {
  if (!g_androidUtilHandler) return wxID_CANCEL;

  //  Validate access to SAF
  int seq = g_android_sequence++;

  if (!ValidateSAFPermissions(seq)) {
    // TODO On call back, Post a message on screen "Permissionss approved
    return wxID_OK;
  }

  // Prepare the callback redirector and add to map
  // TODO  Need a new seq here?
  std::function<int(int, const std::string)> callback_func =
      androidImportGPXSystem_callback;
  android_callback_map[seq] = callback_func;

  AndroidRequestState &state = g_request_state[seq];
  state.done.store(false);
  state.result.clear();
  state.status.store(false);

  wxString jni_result = AndroidBridge::GetInstance().Call(MakeCommand(
      seq, "FILE_CHOOSER_SAF", "initialDir", initDir.ToStdString(), "title",
      title.ToStdString(), "suggestion", suggestion.ToStdString(), "wildcard",
      wildcard.ToStdString()));

  if (!jni_result.StartsWith("OK")) return wxID_CANCEL;  // Java Error

  auto start = std::chrono::steady_clock::now();
  wxEventLoopBase *loop = wxEventLoopBase::GetActive();

  while (!state.done.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      break;
    }

    if (loop) {
      loop->YieldFor(wxEVT_CATEGORY_UI | wxEVT_CATEGORY_USER_INPUT |
                     wxEVT_CATEGORY_THREAD);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  if (!state.done.load()) {  // logic error
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  // Check for cancel
  if (!state.status.load()) {
    g_request_state.erase(seq);
    return wxID_CANCEL;
  }

  return wxID_OK;
}

int androidImportGPXSystem_callback(int seq, const std::string msg_text) {
  auto it = g_request_state.find(seq);
  if (it == g_request_state.end()) return -1;  // error, missing request_state

  it->second.status.store(false, std::memory_order_release);

  nlohmann::json msg = nlohmann::json::parse(msg_text);
  std::string eventName = msg.value("event", "");
  if (eventName.empty()) {
    qDebug() << "JNI EVENT ERROR: missing event name";
    // Always mark state "done"
    it->second.done.store(true, std::memory_order_release);
    return -1;
  }

  if (eventName == "safFileOpenCancelled") {
    it->second.done.store(true, std::memory_order_release);
    return 0;
  }

  if (eventName == "safFileOpenSelected") {
    std::string uri = msg.value("uri", "");
    if (!uri.length()) {
      // Always mark state "done"
      it->second.done.store(true, std::memory_order_release);
      return 0;
    }

    wxString destination_file = androidGetCacheDir();
    destination_file += wxFileName::GetPathSeparator();
    destination_file += msg.value("filename", "");

    // content://com.android.externalstorage.documents/document/primary%3ADocuments%2Ftest4.gpx
    AndroidSecureCopyFile(wxString(uri), destination_file);
    if (::wxFileExists(destination_file)) {
      wxArrayString file_array;
      file_array.Add(destination_file);
      ImportFileArray(file_array, g_android_import_islayer,
                      g_android_import_ispersistent, "");
      // TODO
      // androiddeletefile(destination_file);

      it->second.status.store(true, std::memory_order_release);

      // Always mark state "done"
      it->second.done.store(true, std::memory_order_release);
      return 0;
    }
  }

  return -1;
}

bool ValidateSAFPermissions(int seq) {
  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(seq, "ENSURE_TREE_ACCESS", "treeId", "Documents"));
  return (result.IsSameAs("NOP"));
}

bool InvokeJNIPreferences(wxString &initial_settings) {
  wxString result = AndroidBridge::GetInstance().Call(MakeCommand(
      0, "DO_ANDROID_SETTINGS", "initial_settings", initial_settings));
  return true;
}

wxString BuildAndroidSettingsString(void) {
  wxString result;

  //  Start with chart dirs
  if (ChartData) {
    wxArrayString chart_dir_array = ChartData->GetChartDirArrayString();

    for (unsigned int i = 0; i < chart_dir_array.GetCount(); i++) {
      result += _T("ChartDir:");
      result += chart_dir_array[i];
      result += _T(";");
    }
  }

  //  Now the simple Boolean parameters
  result += _T("prefb_lookahead:") +
            wxString(g_bLookAhead == 1 ? _T("1;") : _T("0;"));
  result +=
      _T("prefb_quilt:") + wxString(g_bQuiltEnable == 1 ? _T("1;") : _T("0;"));
  result += _T("prefb_showgrid:") +
            wxString(g_bDisplayGrid == 1 ? _T("1;") : _T("0;"));
  result += _T("prefb_showoutlines:") +
            wxString(g_bShowOutlines == 1 ? _T("1;") : _T("0;"));
  result += _T("prefb_showdepthunits:") +
            wxString(g_bShowDepthUnits == 1 ? _T("1;") : _T("0;"));
  result += _T("prefb_lockwp:") +
            wxString(g_bWayPointPreventDragging == 1 ? _T("1;") : _T("0;"));
  result += _T("prefb_confirmdelete:") +
            wxString(g_bConfirmObjectDelete == 1 ? _T("1;") : _T("0;"));
  result += _T("prefb_expertmode:") +
            wxString(g_bUIexpert == 1 ? _T("1;") : _T("0;"));

  if (ps52plib) {
    result += _T("prefb_showlightldesc:") +
              wxString(ps52plib->m_bShowLdisText == 1 ? _T("1;") : _T("0;"));
    result += _T("prefb_showimptext:") +
              wxString(ps52plib->m_bShowS57ImportantTextOnly == 1 ? _T("1;")
                                                                  : _T("0;"));
    result += _T("prefb_showSCAMIN:") +
              wxString(ps52plib->m_bUseSCAMIN == 1 ? _T("1;") : _T("0;"));
    result += _T("prefb_showsound:") +
              wxString(ps52plib->m_bShowSoundg == 1 ? _T("1;") : _T("0;"));
    result += _T("prefb_showATONLabels:") +
              wxString(ps52plib->m_bShowAtonText == 1 ? _T("1;") : _T("0;"));
  }
  // Some other assorted values
  result += _T("prefs_navmode:") +
            wxString(g_bCourseUp == 0 ? _T("North Up;") : _T("Course Up;"));
  result += _T("prefs_chartInitDir:") + *pInit_Chart_Dir + _T(";");

  wxString s;
  double sf = (g_GUIScaleFactor * 10) + 50.;
  s.Printf(_T("%3.0f;"), sf);
  s.Trim(false);
  result += _T("prefs_UIScaleFactor:") + s;

  sf = (g_ChartScaleFactor * 10) + 50.;
  s.Printf(_T("%3.0f;"), sf);
  s.Trim(false);
  result += _T("prefs_chartScaleFactor:") + s;

  if (ps52plib) {
    wxString nset = _T("Base");
    switch (ps52plib->GetDisplayCategory()) {
      case (DISPLAYBASE):
        nset = _T("Base;");
        break;
      case (STANDARD):
        nset = _T("Standard;");
        break;
      case (OTHER):
        nset = _T("All;");
        break;
      case (MARINERS_STANDARD):
        nset = _T("Mariner Standard;");
        break;
      default:
        nset = _T("Base;");
        break;
    }
    result += _T("prefs_displaycategory:") + nset;

    if (ps52plib->m_nSymbolStyle == PAPER_CHART)
      nset = _T("Paper Chart;");
    else
      nset = _T("Simplified;");
    result += _T("prefs_vectorgraphicsstyle:") + nset;

    if (ps52plib->m_nBoundaryStyle == PLAIN_BOUNDARIES)
      nset = _T("Plain;");
    else
      nset = _T("Symbolized;");
    result += _T("prefs_vectorboundarystyle:") + nset;

    if (S52_getMarinerParam(S52_MAR_TWO_SHADES) == 1.0)
      nset = _T("2;");
    else
      nset = _T("4;");
    result += _T("prefs_vectorchartcolors:") + nset;

    // depth unit conversion factor

    float conv = 1;
    int depthUnit = ps52plib->m_nDepthUnitDisplay;
    if (depthUnit == 0)  // feet
      conv = 0.3048f;    // international definiton of 1 foot is 0.3048 metres
    else if (depthUnit == 2)  // fathoms
      conv = 0.3048f * 6;     // 1 fathom is 6 feet

    s.Printf(_T("%4.2f;"), S52_getMarinerParam(S52_MAR_SHALLOW_CONTOUR) / conv);
    s.Trim(false);
    result += _T("prefs_shallowdepth:") + s;

    s.Printf(_T("%4.2f;"), S52_getMarinerParam(S52_MAR_SAFETY_CONTOUR) / conv);
    s.Trim(false);
    result += _T("prefs_safetydepth:") + s;

    s.Printf(_T("%4.2f;"), S52_getMarinerParam(S52_MAR_DEEP_CONTOUR) / conv);
    s.Trim(false);
    result += _T("prefs_deepdepth:") + s;

    //  Scale slider range from -5 -- 5 in OCPN options.
    //  On Android, the range is 0 -- 100
    //  So, convert
  }

  // Connections

  // Internal GPS.
  for (auto &cp : TheConnectionParams()) {
    if (INTERNAL_GPS == cp->Type) {
      result += _T("prefb_internalGPS:");
      result += cp->bEnabled ? _T("1;") : _T("0;");
    }
    if (SERIAL == cp->Type) {
      if (wxNOT_FOUND != cp->GetPortStr().Find(_T("PL2303"))) {
        result += _T("prefb_PL2303:");
        result += cp->bEnabled ? _T("1;") : _T("0;");
      } else if (wxNOT_FOUND != cp->GetPortStr().Find(_T("dAISy"))) {
        result += _T("prefb_dAISy:");
        result += cp->bEnabled ? _T("1;") : _T("0;");
      } else if (wxNOT_FOUND != cp->GetPortStr().Find(_T("FT232R"))) {
        result += _T("prefb_FT232R:");
        result += cp->bEnabled ? _T("1;") : _T("0;");
      } else if (wxNOT_FOUND != cp->GetPortStr().Find(_T("FT231X"))) {
        result += _T("prefb_FT231X:");
        result += cp->bEnabled ? _T("1;") : _T("0;");
      } else if (wxNOT_FOUND != cp->GetPortStr().Find(_T("USBDP"))) {
        result += _T("prefb_USBDP:");
        result += cp->bEnabled ? _T("1;") : _T("0;");
      }
    }
  }

  wxLogMessage(_T("BuildAndroidSettingsString: ") + result);

  return result;
}

const wxString AUSBNames[] = {
    _T("AUSBSerial:Prolific_PL2303"), _T("AUSBSerial:FTDI_FT232R"),
    _T("AUSBSerial:FTDI_FT231X"),     _T("AUSBSerial:dAISy"),
    _T("AUSBSerial:USBDP"),           _T("LASTENTRY")};
const wxString AUSBPrefs[] = {_T("prefb_PL2303"), _T("prefb_FT232R"),
                              _T("prefb_FT231X"), _T("prefb_dAISy"),
                              _T("prefb_USBDP"),  _T("LASTENTRY")};

int androidApplySettingsString(wxString settings, ArrayOfCDI *pACDI) {
  //  Parse the passed settings string
  bool bproc_InternalGPS = false;
  bool benable_InternalGPS = false;

  int rr = GENERIC_CHANGED;

  // extract chart directories

  if (ChartData) {
    wxStringTokenizer tkd(settings, _T(";"));
    while (tkd.HasMoreTokens()) {
      wxString token = tkd.GetNextToken();

      if (token.StartsWith(_T("ChartDir"))) {
        wxString dir = token.AfterFirst(':');
        if (dir.Length()) {
          ChartDirInfo cdi;
          cdi.fullpath = dir.Trim();
          cdi.magic_number = ChartData->GetMagicNumberCached(dir.Trim());
          pACDI->Add(cdi);
        }
      }
    }

    // Scan for changes
    if (!ChartData->CompareChartDirArray(*pACDI)) {
      rr |= VISIT_CHARTS;
      rr |= CHANGE_CHARTS;
      wxLogMessage(_T("Chart Dir List change detected"));
    }
  }

  wxStringTokenizer tk(settings, _T(";"));
  while (tk.HasMoreTokens()) {
    wxString token = tk.GetNextToken();
    wxString val = token.AfterFirst(':');

    //  Binary switches

    if (token.StartsWith(_T("prefb_lookahead"))) {
      g_bLookAhead = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_quilt"))) {
      g_bQuiltEnable = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_lockwp"))) {
      g_bWayPointPreventDragging = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_showdepthunits"))) {
      g_bShowDepthUnits = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_confirmdelete"))) {
      g_bConfirmObjectDelete = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_showgrid"))) {
      g_bDisplayGrid = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_showoutlines"))) {
      g_bShowOutlines = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_expertmode"))) {
      g_bUIexpert = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefb_internalGPS"))) {
      bproc_InternalGPS = true;
      benable_InternalGPS = val.IsSameAs(_T("1"));
    } else if (token.StartsWith(_T("prefs_navmode"))) {
      g_bCourseUp = val.IsSameAs(_T("Course Up"));
    } else if (token.StartsWith(_T("prefb_trackOnPause"))) {
      g_btrackContinuous = val.IsSameAs(_T("1"));
    }

    //  Strings, etc.

    else if (token.StartsWith(_T("prefs_UIScaleFactor"))) {
      double a;
      if (val.ToDouble(&a)) g_GUIScaleFactor = wxRound((a / 10.) - 5.);
    }

    else if (token.StartsWith(_T("prefs_chartScaleFactor"))) {
      double a;
      if (val.ToDouble(&a)) {
        g_ChartScaleFactor = wxRound((a / 10.) - 5.);
        g_ChartScaleFactorExp =
            g_Platform->GetChartScaleFactorExp(g_ChartScaleFactor);
      }
    }

    else if (token.StartsWith(_T("prefs_chartInitDir"))) {
      *pInit_Chart_Dir = val;
    }

    if (ps52plib) {
      float conv = 1;
      int depthUnit = ps52plib->m_nDepthUnitDisplay;
      if (depthUnit == 0)  // feet
        conv = 0.3048f;    // international definiton of 1 foot is 0.3048 metres
      else if (depthUnit == 2)  // fathoms
        conv = 0.3048f * 6;     // 1 fathom is 6 feet

      if (token.StartsWith(_T("prefb_showsound"))) {
        bool old_val = ps52plib->m_bShowSoundg;
        ps52plib->m_bShowSoundg = val.IsSameAs(_T("1"));
        if (old_val != ps52plib->m_bShowSoundg) rr |= S52_CHANGED;
      } else if (token.StartsWith(_T("prefb_showSCAMIN"))) {
        bool old_val = ps52plib->m_bUseSCAMIN;
        ps52plib->m_bUseSCAMIN = val.IsSameAs(_T("1"));
        if (old_val != ps52plib->m_bUseSCAMIN) rr |= S52_CHANGED;
      } else if (token.StartsWith(_T("prefb_showimptext"))) {
        bool old_val = ps52plib->m_bShowS57ImportantTextOnly;
        ps52plib->m_bShowS57ImportantTextOnly = val.IsSameAs(_T("1"));
        if (old_val != ps52plib->m_bShowS57ImportantTextOnly) rr |= S52_CHANGED;
      } else if (token.StartsWith(_T("prefb_showlightldesc"))) {
        bool old_val = ps52plib->m_bShowLdisText;
        ps52plib->m_bShowLdisText = val.IsSameAs(_T("1"));
        if (old_val != ps52plib->m_bShowLdisText) rr |= S52_CHANGED;
      } else if (token.StartsWith(_T("prefb_showATONLabels"))) {
        bool old_val = ps52plib->m_bShowAtonText;
        ps52plib->m_bShowAtonText = val.IsSameAs(_T("1"));
        if (old_val != ps52plib->m_bShowAtonText) rr |= S52_CHANGED;
      }

      else if (token.StartsWith(_T("prefs_displaycategory"))) {
        _DisCat old_nset = ps52plib->GetDisplayCategory();

        _DisCat nset = DISPLAYBASE;
        if (wxNOT_FOUND != val.Lower().Find(_T("base")))
          nset = DISPLAYBASE;
        else if (wxNOT_FOUND != val.Lower().Find(_T("mariner")))
          nset = MARINERS_STANDARD;
        else if (wxNOT_FOUND != val.Lower().Find(_T("standard")))
          nset = STANDARD;
        else if (wxNOT_FOUND != val.Lower().Find(_T("all")))
          nset = OTHER;

        if (nset != old_nset) {
          rr |= S52_CHANGED;
          ps52plib->SetDisplayCategory(nset);
        }
      }

      else if (token.StartsWith(_T("prefs_shallowdepth"))) {
        double old_dval = S52_getMarinerParam(S52_MAR_SHALLOW_CONTOUR);
        double dval;
        if (val.ToDouble(&dval)) {
          if (fabs(dval - old_dval) > .001) {
            S52_setMarinerParam(S52_MAR_SHALLOW_CONTOUR, dval * conv);
            rr |= S52_CHANGED;
          }
        }
      }

      else if (token.StartsWith(_T("prefs_safetydepth"))) {
        double old_dval = S52_getMarinerParam(S52_MAR_SAFETY_CONTOUR);
        double dval;
        if (val.ToDouble(&dval)) {
          if (fabs(dval - old_dval) > .001) {
            S52_setMarinerParam(S52_MAR_SAFETY_CONTOUR, dval * conv);
            rr |= S52_CHANGED;
          }
        }
      }

      else if (token.StartsWith(_T("prefs_deepdepth"))) {
        double old_dval = S52_getMarinerParam(S52_MAR_DEEP_CONTOUR);
        double dval;
        if (val.ToDouble(&dval)) {
          if (fabs(dval - old_dval) > .001) {
            S52_setMarinerParam(S52_MAR_DEEP_CONTOUR, dval * conv);
            rr |= S52_CHANGED;
          }
        }
      }

      else if (token.StartsWith(_T("prefs_vectorgraphicsstyle"))) {
        LUPname old_LUP = ps52plib->m_nSymbolStyle;

        if (wxNOT_FOUND != val.Lower().Find(_T("paper")))
          ps52plib->m_nSymbolStyle = PAPER_CHART;
        else if (wxNOT_FOUND != val.Lower().Find(_T("simplified")))
          ps52plib->m_nSymbolStyle = SIMPLIFIED;

        if (old_LUP != ps52plib->m_nSymbolStyle) rr |= S52_CHANGED;

      }

      else if (token.StartsWith(_T("prefs_vectorboundarystyle"))) {
        LUPname old_LUP = ps52plib->m_nBoundaryStyle;

        if (wxNOT_FOUND != val.Lower().Find(_T("plain")))
          ps52plib->m_nBoundaryStyle = PLAIN_BOUNDARIES;
        else if (wxNOT_FOUND != val.Lower().Find(_T("symbolized")))
          ps52plib->m_nBoundaryStyle = SYMBOLIZED_BOUNDARIES;

        if (old_LUP != ps52plib->m_nBoundaryStyle) rr |= S52_CHANGED;

      }

      else if (token.StartsWith(_T("prefs_vectorchartcolors"))) {
        double old_dval = S52_getMarinerParam(S52_MAR_TWO_SHADES);

        if (wxNOT_FOUND != val.Lower().Find(_T("2")))
          S52_setMarinerParam(S52_MAR_TWO_SHADES, 1.);
        else if (wxNOT_FOUND != val.Lower().Find(_T("4")))
          S52_setMarinerParam(S52_MAR_TWO_SHADES, 0.);

        double new_dval = S52_getMarinerParam(S52_MAR_TWO_SHADES);
        if (fabs(new_dval - old_dval) > .1) {
          rr |= S52_CHANGED;
        }
      }
    }
  }

  // Process Internal GPS Connection
  if (bproc_InternalGPS) {
    //  Does the connection already exist?
    ConnectionParams *pExistingParams = NULL;
    ConnectionParams *cp = NULL;

    for (auto &xcp : TheConnectionParams()) {
      if (INTERNAL_GPS == xcp->Type) {
        pExistingParams = xcp;
        cp = xcp;
        break;
      }
    }

    bool b_action = true;
    if (pExistingParams) {
      if (pExistingParams->bEnabled == benable_InternalGPS)
        b_action = false;  // nothing to do...
      else
        cp->bEnabled = benable_InternalGPS;
    } else if (benable_InternalGPS) {  //  Need a new Params
      // make a generic config string for InternalGPS.
      wxString sGPS = _T("2;3;;0;0;;0;1;0;0;;0;;1;0;0;0;0");  // 17 parms
      ConnectionParams *new_params = new ConnectionParams(sGPS);

      new_params->bEnabled = benable_InternalGPS;
      TheConnectionParams().push_back(new_params);
      cp = new_params;
    }

    if (b_action && cp) {  // something to do?
// FIXME (dave)
#if 0

      // Terminate and remove any existing stream with the same port name
      DataStream *pds_existing = g_pMUX->FindStream(cp->GetDSPort());
      if (pds_existing) g_pMUX->StopAndRemoveStream(pds_existing);

      if (cp->bEnabled) {
        dsPortType port_type = cp->IOSelect;
        DataStream *dstr =
            makeSerialDataStream(g_pMUX, cp->Type, cp->GetDSPort(),
                                 wxString::Format(wxT("%i"), cp->Baudrate),
                                 port_type, cp->Priority, cp->Garmin);

#if 0
                DataStream *dstr = new DataStream( g_pMUX,
                                                   cp->Type,
                                                   cp->GetDSPort(),
                                                   wxString::Format(wxT("%i"), cp->Baudrate),
                                                                    port_type,
                                                                    cp->Priority,
                                                                    cp->Garmin);
#endif
        dstr->SetInputFilter(cp->InputSentenceList);
        dstr->SetInputFilterType(cp->InputSentenceListType);
        dstr->SetOutputFilter(cp->OutputSentenceList);
        dstr->SetOutputFilterType(cp->OutputSentenceListType);
        dstr->SetChecksumCheck(cp->ChecksumCheck);

        g_pMUX->AddStream(dstr);

        cp->b_IsSetup = true;
      }
#endif
    }
  }

  // Process USB Serial Connections
  bool b_newGlobalSettings = false;
  int i = 0;
  while (wxNOT_FOUND == AUSBPrefs[i].Find(_T("LASTENTRY"))) {
    wxStringTokenizer tk(settings, _T(";"));
    while (tk.HasMoreTokens()) {
      wxString token = tk.GetNextToken();
      wxString pref = token.BeforeFirst(':');
      wxString val = token.AfterFirst(':');
      wxString extraString;

      bool benabled = false;

      if (pref.IsSameAs(AUSBPrefs[i])) {
        wxLogMessage(_T("pref: ") + pref);
        wxLogMessage(_T("val: ") + val);

        if (pref.Contains(_T("USBDP"))) {
          extraString = val.AfterFirst(':');
          wxLogMessage(_T("extra: ") + extraString);
        }

        wxLogMessage(_T("found pref ") + pref);

        //  Does the connection already exist?
        ConnectionParams *pExistingParams = NULL;
        ConnectionParams *cp = NULL;

        wxString target = AUSBNames[i] + _T("-") + extraString;

        for (auto &xcp : TheConnectionParams()) {
          wxLogMessage(_T("    Checking: ") + target + " .. " +
                       xcp->GetDSPort());

          if ((SERIAL == xcp->Type) &&
              (target.IsSameAs(xcp->GetDSPort().AfterFirst(':')))) {
            pExistingParams = xcp;
            cp = xcp;
            benabled = val.BeforeFirst(':').IsSameAs(_T("1"));
            break;
          }
        }

        bool b_action = true;
        if (pExistingParams) {
          wxLogMessage(_T("Using existing connection  ") + target);

          if (pExistingParams->bEnabled == benabled) {
            b_action = false;  // nothing to do...
          } else
            cp->bEnabled = benabled;
        } else if (val.BeforeFirst(':').IsSameAs(
                       _T("1"))) {  //  Need a new Params
          // make a generic config string.
          // 0;1;;0;0;/dev/ttyS0;4800;1;0;0;;0;;1;0;0;0;0        17 parms

          wxString sSerial = _T("0;1;;0;0;");
          sSerial += AUSBNames[i];
          sSerial += _T("-") + extraString;
          sSerial += _T(";4800;1;0;0;;0;;1;0;0;0;0");

          wxLogMessage(_T("Adding connection  ") + sSerial);

          ConnectionParams *new_params = new ConnectionParams(sSerial);

          new_params->bEnabled = true;
          TheConnectionParams().push_back(new_params);
          cp = new_params;
          rr |= NEED_NEW_OPTIONS;
        }

        if (b_action && cp) {  // something to do?
// FIXME (dave)
#if 0
            rr |= NEED_NEW_OPTIONS;

            // Terminate and remove any existing stream with the same port name
            DataStream *pds_existing = g_pMUX->FindStream(cp->GetDSPort());
            if (pds_existing) g_pMUX->StopAndRemoveStream(pds_existing);

            if (cp->bEnabled) {
              dsPortType port_type = cp->IOSelect;
#if 0
                            DataStream *dstr = new DataStream( g_pMUX,
                                                               cp->Type,
                                                               cp->GetDSPort(),
                                                               wxString::Format(wxT("%i"), cp->Baudrate),
                                                               port_type,
                                                               cp->Priority,
                                                               cp->Garmin);
#endif
              DataStream *dstr = makeSerialDataStream(
                  g_pMUX, cp->Type, cp->GetDSPort(),
                  wxString::Format(wxT("%i"), cp->Baudrate), port_type,
                  cp->Priority, cp->Garmin);

              dstr->SetInputFilter(cp->InputSentenceList);
              dstr->SetInputFilterType(cp->InputSentenceListType);
              dstr->SetOutputFilter(cp->OutputSentenceList);
              dstr->SetOutputFilterType(cp->OutputSentenceListType);
              dstr->SetChecksumCheck(cp->ChecksumCheck);

              g_pMUX->AddStream(dstr);
              cp->b_IsSetup = true;
            }
#endif
        }
      }
    }  // found pref

    i++;
  }  // while

  return rr;
}

bool DoAndroidPreferences(void) {
  wxLogMessage(_T("Start DoAndroidPreferences"));

  wxString settings = BuildAndroidSettingsString();

  wxLogMessage(_T("Call InvokeJNIPreferences"));
  InvokeJNIPreferences(settings);

  return true;
}

wxString doAndroidPOST(const wxString &url, wxString &parms, int timeoutMsec) {
  // Here is a small test script:
  /*
    wxString userURL(_T("https://o-charts.org/shop/index.php"));
    userURL +=_T("?fc=module&module=occharts&controller=apioesu");

    wxString loginParms;
    loginParms += _T("taskId=");
    loginParms += "login2";
    loginParms += "&username=dsr";
    loginParms += "&password=none";

    wxString result;
    OCPN_postDataHttp(userURL, loginParms, result, 30);
  */

  //  Start a timer to poll for results
  if (g_androidUtilHandler) {
    g_androidUtilHandler->m_eventTimer.Stop();
    g_androidUtilHandler->m_poll_done = false;

    androidShowBusyIcon();

    wxString stimeout;
    stimeout.Printf(_T("%d"), timeoutMsec);
    wxString result = AndroidBridge::GetInstance().Call(
        MakeCommand(0, "HTTP_POST_ASYNC", "url", url, "parms", parms,
                    "stimeout", stimeout));

    if (result == _T("OK")) {
      qDebug() << "doHttpPostAsync ResultOK, starting spin loop";
      g_androidUtilHandler->m_action = ACTION_POSTASYNC_END;
      g_androidUtilHandler->m_eventTimer.Start(500, wxTIMER_CONTINUOUS);

      //  Spin, waiting for result
      while (!g_androidUtilHandler->m_poll_done) {
        wxMilliSleep(50);
        wxSafeYield(NULL, true);
      }

      qDebug() << "out of spin loop";
      g_androidUtilHandler->m_action = ACTION_NONE;
      g_androidUtilHandler->m_eventTimer.Stop();
      androidHideBusyIcon();

      wxString presult = g_androidUtilHandler->GetStringResult();

      return presult;
    } else {
      qDebug() << "doHttpPostAsync Result NOT OK";
      androidHideBusyIcon();
    }
  }

  return wxEmptyString;
}

int validateAndroidWriteLocation(const wxString &destination) {
  // validate the destination, as it might be on SDCard
  wxString val_result = AndroidBridge::GetInstance().Call(MakeCommand(
      0, "VALIDATE_WRITE_LOCATION", "destination", destination, "spare", "",
      "action", OCPN_ACTION_DOWNLOAD_VALID, "parm", 0));

  if (val_result.IsSameAs(_T("Pending")))
    return 0;  //  SAF Dialog is going to run
  else
    return 1;  // All well.
}

int startAndroidFileDownload(const wxString &url, const wxString &destination,
                             wxEvtHandler *evh, long *dl_id) {
  //    if(evh)
  {
    s_bdownloading = true;
    s_requested_url = url;
    s_download_evHandler = evh;
    s_download_destination = destination;

    wxString result = AndroidBridge::GetInstance().Call(MakeCommand(
        0, "DOWNLOAD_FILE", "in_url", url, "out_file", destination));

    androidShowBusyIcon();

    if (result.IsSameAs(_T("NOK"))) return 1;  // general error

    //      wxLogMessage(_T("downloads2s result: ") + result);
    long dl_ID = 0;
    wxStringTokenizer tk(result, _T(";"));
    if (tk.HasMoreTokens()) {
      wxString token = tk.GetNextToken();
      if (token.IsSameAs(_T("OK"))) {
        token = tk.GetNextToken();
        token.ToLong(&dl_ID);
        if (dl_id) *dl_id = dl_ID;

        return 0;
      }
    }
  }

  return -1;
}

int queryAndroidFileDownload(long dl_ID, wxString *result) {
  //    qDebug() << dl_ID;

  wxString stat = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "GET_DOWNLOAD_STATUS", "parameter", (int)dl_ID));
  if (result) *result = stat;

  //    wxLogMessage( _T("queryAndroidFileDownload: ") + stat);

  if (stat.IsSameAs(_T("NOK")))
    return 1;  // general errorM
  else
    return 0;
}

void finishAndroidFileDownload(void) {
  s_bdownloading = false;
  s_requested_url.Clear();
  s_download_evHandler = NULL;
  s_download_destination.Clear();
  androidHideBusyIcon();

  return;
}

void cancelAndroidFileDownload(long dl_ID) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "CANCEL_DOWNLOAD", "parameter", (int)dl_ID));
}

/*
bool AndroidUnzip(wxString &zipFile, wxString &destDir, int nStrip,
                  bool bRemoveZip) {
  wxString ns;
  ns.Printf(_T("%d"), nStrip);

  wxString br;
  br.Printf(_T("%d"), bRemoveZip);

  wxString stat = callActivityMethod_s4s("unzipFile", zipFile, destDir, ns, br);

  if (wxNOT_FOUND == stat.Find(_T("OK"))) return false;

  qDebug() << "unzip start";

  bool bDone = false;
  while (!bDone) {
    wxMilliSleep(1000);
    wxSafeYield(NULL, true);

    qDebug() << "unzip poll";

    // wxString result = callActivityMethod_ss("getUnzipStatus", _T(""));
    wxString result = AndroidBridge::GetInstance().Call(
        MakeCommand(0, "GET_UNZIP_STATUS", "sparameter", ""));

    if (wxNOT_FOUND != result.Find(_T("DONE"))) bDone = true;
  }
  qDebug() << "unzip done";

  return true;
}
*/

wxString getFontQtStylesheet(wxFont *font) {
  // wxString classes = _T("QLabel, QPushButton, QTreeWidget, QTreeWidgetItem,
  // QCheckBox");
  wxString classes = _T("QWidget ");

  wxString qstyle = classes + _T("{  font-family: ") + font->GetFaceName() +
                    _T(";font-style: ");
  switch (font->GetStyle()) {
    case wxFONTSTYLE_ITALIC:
      qstyle += _T("italic;");
      break;
    case wxFONTSTYLE_NORMAL:
    default:
      qstyle += _T("normal;");
      break;
  }
  qstyle += _T("font-weight: ");
  switch (font->GetWeight()) {
    case wxFONTWEIGHT_BOLD:
      qstyle += _T("bold;");
      break;
    case wxFONTWEIGHT_LIGHT:
      qstyle += _T("light;");
      break;
    case wxFONTWEIGHT_NORMAL:
    default:
      qstyle += _T("normal;");
      break;
  }

  qstyle += _T("font-size: ");
  wxString fontSize;
  fontSize.Printf(_T("%dpt }"), font->GetPointSize());
  qstyle += fontSize;

  //  Oddity here....
  //  If this line is active, this particular style is applied to ListCtrl()
  //  in PlugIns, But not TreeCtrl.....
  //  ????
  // qstyle += _T("QTreeWidget::item{ border-color:red; border-style:outset;
  // border-width:2px; color:black; }");

  return qstyle;
}

void androidPlaySound(const wxString soundfile,
                      o_sound_private::AndroidSound *sound) {
  s_soundPlaying = sound;
  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "PLAY_SOUND", "filename", soundfile));
}

wxString androidGetSupplementalLicense(void) {
  wxString result =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_MAPI_LICENSE"));

  result += AndroidSuppLicense;

  return result;
}

wxArrayString androidTraverseDir(wxString dir, wxString filespec) {
  wxArrayString result;
  if (g_Android_SDK_Version !=
      17)  // skip unless running Android 4.2.2, especially Samsung...
    return result;

  wxString ir = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "GET_FILE_LIST", "directory", dir, "filespec", filespec));

  wxStringTokenizer tk(ir, _T(";"));
  while (tk.HasMoreTokens()) {
    result.Add(tk.GetNextToken());
  }

  return result;
}

void androidEnableOptionsMenu(bool bEnable) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "ENABLE_OPTIONS_MENU", "parameter", (int)bEnable));
}

//    Android specific style sheet management

//  ------------Runtime modified globals
QString qtStyleSheetDialog;
QString qtStyleSheetListBook;
QString qtStyleSheetScrollbars;

//--------------Stylesheet prototypes

//  Generic dialog stylesheet
//  Typically adjusted at runtime for display density

QString qtStyleSheetDialogProto =
    "\
QSlider::groove\
{\
    border: 1px solid #999999;\
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #E6E6E6, stop:1 #EEEEEE);\
}\
QSlider::groove:disabled\
{\
    background: #efefef;\
}\
\
QSlider::handle\
{\
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #7cb0e9, stop:1 #7cb0e9);\
    border: 1px solid #5c5c5c;\
    border-radius: 3px;\
    width: 80px;\
    height: 45px;\
}\
\
QSlider::handle:disabled\
{\
    background: #D3D0CD;\
}\
\
QScrollBar:horizontal {\
    border: 0px solid grey;\
    background-color: transparent;\
    height: 4px;\
    margin: 0px 1px 0 1px;\
}\
QScrollBar::handle:horizontal {\
    background-color: rgb(150, 150, 150);\
    min-width: 20px;\
}\
QScrollBar::add-line:horizontal {\
    border: 0px solid grey;\
    background: transparent;\
    width: 1px;\
    subcontrol-position: right;\
    subcontrol-origin: margin;\
}\
\
QScrollBar::sub-line:horizontal {\
    border: 0px solid grey;\
    background: transparent;\
    width: 1px;\
    subcontrol-position: left;\
    subcontrol-origin: margin;\
}\
\
QScrollBar:vertical {\
    border: 0px solid grey;\
    background-color: transparent;\
    width: 4px;\
    margin: 1px 0px 1px 0px;\
}\
QScrollBar::handle:vertical {\
    background-color: rgb(150, 150, 150);\
    min-height: 20px;\
}\
QScrollBar::add-line:vertical {\
    border: 0px solid grey;\
    background: transparent;\
    height: 1px;\
    subcontrol-position: top;\
    subcontrol-origin: margin;\
}\
\
QScrollBar::sub-line:vertical {\
    border: 0px solid grey;\
    background: transparent;\
    height: 1px;\
    subcontrol-position: bottom;\
    subcontrol-origin: margin;\
}\
\
QTreeWidget QScrollBar:vertical {\
    border: 0px solid grey;\
    background-color: rgb(240, 240, 240);\
    width: 35px;\
    margin: 1px 0px 1px 0px;\
}\
QTreeWidget QScrollBar::handle:vertical {\
    background-color: rgb(200, 200, 200);\
    min-height: 20px;\
    border-radius: 10px;\
}\
QTreeWidget QScrollBar::add-line:vertical {\
    border: 0px solid grey;\
    background: #32CC99;\
    height: 0px;\
    subcontrol-position: top;\
    subcontrol-origin: margin;\
}\
\
QTreeWidget QScrollBar::sub-line:vertical {\
    border: 0px solid grey;\
    background: #32CC99;\
    height: 0px;\
    subcontrol-position: bottom;\
    subcontrol-origin: margin;\
}\
\
QTreeWidget QScrollBar:horizontal {\
    border: 0px solid grey;\
    background-color: rgb(240, 240, 240);\
    height: 35px;\
    margin: 0px 1px 0 1px;\
}\
QTreeWidget QScrollBar::handle:horizontal {\
    background-color: rgb(200, 200, 200);\
    min-width: 20px;\
    border-radius: 10px;\
}\
QTreeWidget QScrollBar::add-line:horizontal {\
    border: 0px solid grey;\
    background: #32CC99;\
    width: 0px;\
    subcontrol-position: right;\
    subcontrol-origin: margin;\
}\
\
QTreeWidget QScrollBar::sub-line:horizontal {\
    border: 0px solid grey;\
    background: #32CC99;\
    width: 0px;\
    subcontrol-position: left;\
    subcontrol-origin: margin;\
}\
\
#OCPNCheckedListCtrl QScrollBar::vertical {\
    border: 0px solid grey;\
    background-color: rgb(240, 240, 240);\
    width: 45px;\
    margin: 1px 0px 1px 0px;\
}\
#OCPNCheckedListCtrl QScrollBar::handle:vertical {\
    background-color: rgb(180, 180, 180);\
    min-height: 45px;\
    border-radius: 6px;\
}\
#OCPNCheckedListCtrl QScrollBar::add-line:vertical {\
    border: 0px solid grey;\
    background: #32CC99;\
    height: 0px;\
    subcontrol-position: top;\
    subcontrol-origin: margin;\
}\
\
#OCPNCheckedListCtrl QScrollBar::sub-line:vertical {\
    border: 0px solid grey;\
    background: #32CC99;\
    height: 0px;\
    subcontrol-position: bottom;\
    subcontrol-origin: margin;\
}";

QString qtStyleSheetScrollbarsProto =
    "\
QScrollBar:horizontal {\
    border: 0px solid grey;\
    background-color: transparent;\
    height: 35px;\
    margin: 0px 1px 0 1px;\
}\
QScrollBar::handle:horizontal {\
    background-color: #7cb0e9;\
    min-width: 20px;\
}\
QScrollBar::add-line:horizontal {\
    border: 0px solid grey;\
    background: transparent;\
    width: 1px;\
    subcontrol-position: right;\
    subcontrol-origin: margin;\
}\
\
QScrollBar::sub-line:horizontal {\
    border: 0px solid grey;\
    background: transparent;\
    width: 1px;\
    subcontrol-position: left;\
    subcontrol-origin: margin;\
}\
\
QScrollBar:vertical {\
    border: 0px solid grey;\
    background-color: transparent;\
    width: 35px;\
    margin: 1px 0px 1px 0px;\
}\
QScrollBar::handle:vertical {\
    background-color: #7cb0e9;\
    min-height: 20px;\
}\
QScrollBar::add-line:vertical {\
    border: 0px solid grey;\
    background: transparent;\
    height: 1px;\
    subcontrol-position: top;\
    subcontrol-origin: margin;\
}\
\
QScrollBar::sub-line:vertical {\
    border: 0px solid grey;\
    background: transparent;\
    height: 1px;\
    subcontrol-position: bottom;\
    subcontrol-origin: margin;\
}";

QString qtStyleSheetWideScrollBars =
    "QScrollBar:horizontal {\
border: 0px solid grey;\
background-color: rgb(240, 240, 240);\
height: 50px;\
margin: 0px 1px 0 1px;\
}\
QScrollBar::handle:horizontal {\
background-color: rgb(200, 200, 200);\
min-width: 20px;\
border-radius: 10px;\
}\
QScrollBar::add-line:horizontal {\
border: 0px solid grey;\
background: #32CC99;\
width: 0px;\
subcontrol-position: right;\
subcontrol-origin: margin;\
}\
QScrollBar::sub-line:horizontal {\
border: 0px solid grey;\
background: #32CC99;\
width: 0px;\
subcontrol-position: left;\
subcontrol-origin: margin;\
}\
QScrollBar:vertical {\
border: 0px solid grey;\
background-color: rgb(240, 240, 240);\
width: 50px;\
margin: 1px 0px 1px 0px;\
}\
QScrollBar::handle:vertical {\
background-color: rgb(200, 200, 200);\
min-height: 50px;\
border-radius: 10px;\
}\
QScrollBar::add-line:vertical {\
border: 0px solid grey;\
background: #32CC99;\
height: 0px;\
subcontrol-position: top;\
subcontrol-origin: margin;\
}\
QScrollBar::sub-line:vertical {\
border: 0px solid grey;\
background: #32CC99;\
height: 0px;\
subcontrol-position: bottom;\
subcontrol-origin: margin;\
}\
QCheckBox {\
spacing: 25px;\
}\
QCheckBox::indicator {\
width: 30px;\
height: 30px;\
}\
";

std::string prepareStyleIcon(wxString icon_file, int size) {
  wxString data_locn = g_Platform->GetSharedDataDir();
  data_locn.Append(_T("styles/"));

  wxString file = data_locn + icon_file;

  wxImage Image(file, wxBITMAP_TYPE_PNG);
  wxImage scaledImage = Image.Scale(size, size, wxIMAGE_QUALITY_HIGH);

  wxString save_file = g_Platform->GetPrivateDataDir() + _T("/") + icon_file;
  scaledImage.SaveFile(save_file, wxBITMAP_TYPE_PNG);

  wxCharBuffer buf = save_file.ToUTF8();
  std::string ret(buf);
  return ret;
}

QString prepareAndroidSliderStyleSheet(int sliderWidth) {
  QString qtStyleSheetSlider;

  //  Create and fix up the qtStyleSheetDialog for generic dialog

  // adjust the Slider specification

  int slider_handle_width =
      wxMax(g_Platform->GetDisplayDPmm() * 6, sliderWidth / 5);

  char sb[600];
  snprintf(
      sb, sizeof(sb),
      "QSlider::groove { border: 1px solid #999999;  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #E6E6E6, stop:1 #EEEEEE); } \
    QSlider::groove:disabled { background: #efefef; } \
    QSlider::handle { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #7cb0e9, stop:1 #7cb0e9); border: 1px solid #5c5c5c; \
    border-radius: 3px; width: %dpx; height: 45px; } \
    QSlider::handle:disabled { background: #D3D0CD;}",
      slider_handle_width);

  qtStyleSheetSlider.append(sb);

  return qtStyleSheetSlider;
}

void prepareAndroidStyleSheets() {
  //  Create and fix up the qtStyleSheetDialog for generic dialog
  qtStyleSheetDialog.clear();
  qtStyleSheetDialog.append(qtStyleSheetDialogProto);

  // add the Slider specification

  int slider_handle_width = g_Platform->GetDisplayDPmm() * 6;

  char sb[1000];
  snprintf(
      sb, sizeof(sb),
      "QSlider::groove { border: 1px solid #999999;  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #E6E6E6, stop:1 #EEEEEE); } \
    QSlider::groove:disabled { background: #efefef; } \
    QSlider::handle { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #7cb0e9, stop:1 #7cb0e9); border: 1px solid #5c5c5c; \
    border-radius: 3px; width: %dpx; height: 45px; } \
    QSlider::handle:disabled { background: #D3D0CD;}",
      slider_handle_width);

  qtStyleSheetDialog.append(sb);

  // add the checkbox specification
  int cbSize = 30 * getAndroidDisplayDensity();
  char cb[400];

  // icons
  // Checked box
  std::string cbs = prepareStyleIcon(_T("chek_full.png"), cbSize);
  //  Empty box
  std::string ucbs = prepareStyleIcon(_T("chek_empty.png"), cbSize);

  snprintf(cb, sizeof(cb),
           "QCheckBox { spacing: 25px;}\
    QCheckBox::indicator { width: %dpx;   height: %dpx;}\
    QCheckBox::indicator:checked {image: url(%s);}\
    QCheckBox::indicator:unchecked {image: url(%s);}",
           cbSize, cbSize, cbs.c_str(), ucbs.c_str());

  qtStyleSheetDialog.append(cb);

  //   The qTabBar buttons as in a listbook
  qtStyleSheetListBook.clear();

  // compute the tabbar button size
  int tbbSize = 50 * getAndroidDisplayDensity();
  char tbb[400];

  std::string tbbl = prepareStyleIcon(_T("tabbar_button_left.png"), tbbSize);
  std::string tbbr = prepareStyleIcon(_T("tabbar_button_right.png"), tbbSize);

  snprintf(tbb, sizeof(tbb),
           "QTabBar::scroller { width: %dpx; }\
    QTabBar QToolButton::right-arrow { image: url(%s); }\
    QTabBar QToolButton::left-arrow { image: url(%s); }",
           tbbSize, tbbr.c_str(), tbbl.c_str());

  qtStyleSheetListBook.append(tbb);

  // A simple stylesheet with scrollbars only
  qtStyleSheetScrollbars.clear();
  qtStyleSheetScrollbars.append(qtStyleSheetScrollbarsProto);
}

void setChoiceStyleSheet(wxChoice *win, int refDim) {
  // qDebug() << "refDim" << refDim;

  float fontDimFloat = ((float)refDim) * 0.5;
  int fontDim = (int)fontDimFloat;
  int pixRadius = refDim / 4;

  QString styleString;
  char sb[1400];

  //  This one control the appearance of the "un-dropped" control.
  snprintf(sb, sizeof(sb),
           "QComboBox { font-size: %dpx; font-weight: bold; min-height: %dpx; "
           "color: rgb(0,0,0); background-color: rgb(250,250,250); }",
           fontDim, refDim);
  styleString.append(sb);

  // This one controls the color and style of the drop list items
  snprintf(sb, sizeof(sb),
           "QComboBox QListView::item { color: rgb(0,0,0); background-color: "
           "rgb(95, 163, 237); }");
  styleString.append(sb);

  // This one controls the drop list font
  snprintf(sb, sizeof(sb),
           "QComboBox QAbstractItemView { font-size: %dpx; font-weight: bold;}",
           fontDim);
  styleString.append(sb);

  // This one is necessary to set min height of drop list items, otherwise
  // they are squished.
  snprintf(sb, sizeof(sb),
           "QComboBox QAbstractItemView::item {  min-height: %dpx; border: "
           "10px outset darkgray; border-radius: %dpx;  }",
           refDim, pixRadius);
  styleString.append(sb);

  // qDebug() << styleString;

  win->GetHandle()->setView(new QListView());  // Magic
  win->GetHandle()->setStyleSheet(styleString);
}

void setMenuStyleSheet(wxMenu *win, const wxFont &font) {
  if (!win) return;

  int points = font.GetPointSize();
  int fontPix = points / g_Platform->getFontPointsperPixel();

  // qDebug() << points << g_Platform->getFontPointsperPixel() << fontPix;

  QString styleString;
  char sb[1400];

  snprintf(sb, sizeof(sb), "QMenu { font: bold %dpx; }", fontPix);
  styleString.append(sb);

  snprintf(sb, sizeof(sb),
           "QMenu::separator { height: 4px; background: lightblue; "
           "margin-left: 10px; margin-right: 5px; }");
  styleString.append(sb);

  // qDebug() << styleString;

  win->GetHandle()->setStyleSheet(styleString);
}

QString getAdjustedDialogStyleSheet() { return qtStyleSheetDialog; }

QString getListBookStyleSheet() { return qtStyleSheetListBook; }

QString getScrollBarsStyleSheet() { return qtStyleSheetScrollbars; }

QString getWideScrollBarsStyleSheet() { return qtStyleSheetWideScrollBars; }

//      SVG Support
wxBitmap loadAndroidSVG(const wxString filename, unsigned int width,
                        unsigned int height) {
  wxCharBuffer abuf = filename.ToUTF8();
  if (abuf.data()) {  // OK conversion?
    std::string s(abuf.data());
    // qDebug() << "loadAndroidSVG" << s.c_str();
  } else {
    qDebug() << "loadAndroidSVG FAIL";
  }

  // Destination file location
  wxString save_file_dir =
      g_Platform->GetPrivateDataDir() + _T("/") + _T("icons");
  if (!wxDirExists(save_file_dir)) wxMkdir(save_file_dir);

  wxFileName fsvg(filename);
  wxFileName fn(save_file_dir + _T("/") + fsvg.GetFullName());
  fn.SetExt(_T("png"));

  // Try to find the target image, at the proper resolution.
  if (fn.FileExists()) {
    wxBitmap bmp_test(fn.GetFullPath(), wxBITMAP_TYPE_PNG);
    if (bmp_test.IsOk()) {
      if ((bmp_test.GetWidth() == (int)width) &&
          (bmp_test.GetHeight() == (int)height))
        return bmp_test;
    }
  }

  wxString val = jni_buildSVGIcon(filename, fn.GetFullPath(), width, height);

  if (val == _T("OK")) {
    //        qDebug() << "OK";

    return wxBitmap(fn.GetFullPath(), wxBITMAP_TYPE_PNG);
  } else {
    return wxBitmap(width, height);
  }
}

wxBitmap loadAndroidSVG(const char *svg, unsigned int width,
                        unsigned int height) {
  auto doc = lunasvg::Document::loadFromData(svg);
  doc->loadFromData(svg);
  lunasvg::Bitmap bitmap = doc->renderToBitmap(width, height, 0xFFFFFFFF);
  uint8_t *data = bitmap.data();
  uint8_t *p_data = data;
  uint8_t *idata = (uint8_t *)malloc(3 * width * height);
  uint8_t *p_idata = idata;

  for (unsigned int i = 0; i < height; i++) {
    for (unsigned int j = 0; j < width; j++) {
      auto b = *p_data++;
      auto g = *p_data++;
      auto r = *p_data++;
      auto a = *p_data++;

      *p_idata++ = r;
      *p_idata++ = g;
      *p_idata++ = b;
    }
  }

  auto image = wxImage(width, height);
  image.SetData(idata);
  return wxBitmap(image);
}

unsigned int androidColorPicker(unsigned int initialColor) {
  if (g_androidUtilHandler) {
    g_androidUtilHandler->m_eventTimer.Stop();
    g_androidUtilHandler->m_poll_done = false;

    wxString val = AndroidBridge::GetInstance().Call(
        MakeCommand(0, "DO_COLOR_PICKER", "parameter", (int)initialColor));

    if (val == _T("OK")) {
      // qDebug() << "ResultOK, starting spin loop";
      g_androidUtilHandler->m_action = ACTION_COLORDIALOG_END;
      g_androidUtilHandler->m_eventTimer.Start(1000, wxTIMER_CONTINUOUS);

      //  Spin, waiting for result
      while (!g_androidUtilHandler->m_poll_done) {
        wxMilliSleep(50);
        wxSafeYield(NULL, true);
      }

      g_androidUtilHandler->m_action = ACTION_NONE;
      g_androidUtilHandler->m_eventTimer.Stop();

      wxString tresult = g_androidUtilHandler->GetStringResult();

      if (tresult.StartsWith(_T("cancel:"))) {
        return initialColor;
      } else if (tresult.StartsWith(_T("color:"))) {
        wxString color = tresult.AfterFirst(':');
        long a;
        color.ToLong(&a);
        unsigned int b = a;
        return b;
      }
    } else {
      qDebug() << "androidColorPicker Result NOT OK";
    }
  }
  return 0;
}

bool AndroidSecureCopyFile(wxString in, wxString out) {
  bool bret = true;
  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "SECURE_COPY_FILE", "in_file", in, "out_file", out));

  return result.Contains("OK");
}

void AndroidRemoveSystemFile(wxString file) {
  AndroidBridge::GetInstance().Call(
      MakeCommand(0, "REMOVE_SYSTEM_FILE", "sparameter", file));
}

void doAndroidPersistShutdownState() {
  qDebug() << "doAndroidPersistShutdownState() starting...";
  wxLogMessage(_T("doAndroidPersistShutdownState() starting..."));

  // Stop tracking
  gFrame->TrackOff();

  //  Give any requesting plugins a PreShutdownHook call
  SendPreShutdownHookToPlugins();

  // We save perspective before closing to restore position next time
  // Pane is not closed so the child is not notified (OnPaneClose)
  if (g_pauimgr) {
    if (g_pAISTargetList) {
      wxAuiPaneInfo &pane = g_pauimgr->GetPane(g_pAISTargetList);
      g_AisTargetList_perspective = g_pauimgr->SavePaneInfo(pane);
      g_pauimgr->DetachPane(g_pAISTargetList);
    }

    pConfig->SetPath(_T ( "/AUI" ));
    pConfig->Write(_T ( "AUIPerspective" ), g_pauimgr->SavePerspective());
  }

  //    Deactivate the PlugIns, allowing them to save state
  PluginLoader::GetInstance()->DeactivateAllPlugIns();

  /*
   Automatically drop an anchorage waypoint, if enabled
   On following conditions:
   1.  In "Cruising" mode, meaning that speed has at some point exceeded 3.0
   kts.
   2.  Current speed is less than 0.5 kts.
   3.  Opencpn has been up at least 30 minutes
   4.  And, of course, opencpn is going down now.
   5.  And if there is no anchor watch set on "anchor..." icon mark // pjotrc
   2010.02.15
   */
  if (g_bAutoAnchorMark) {
    bool watching_anchor = false;  // pjotrc 2010.02.15
    if (pAnchorWatchPoint1)        // pjotrc 2010.02.15
      watching_anchor = (pAnchorWatchPoint1->GetIconName().StartsWith(
          _T("anchor")));    // pjotrc 2010.02.15
    if (pAnchorWatchPoint2)  // pjotrc 2010.02.15
      watching_anchor |= (pAnchorWatchPoint2->GetIconName().StartsWith(
          _T("anchor")));  // pjotrc 2010.02.15

    wxDateTime now = wxDateTime::Now();
    wxTimeSpan uptime = now.Subtract(g_start_time);

    if (!watching_anchor && (g_bCruising) && (gSog < 0.5) &&
        (uptime.IsLongerThan(wxTimeSpan(0, 30, 0, 0))))  // pjotrc 2010.02.15
    {
      //    First, delete any single anchorage waypoint closer than 0.25 NM
      //    from this point This will prevent clutter and database
      //    congestion....
      for (RoutePoint *pr : *pWayPointMan->GetWaypointList()) {
        if (pr->GetName().StartsWith("Anchorage")) {
          double a = gLat - pr->m_lat;
          double b = gLon - pr->m_lon;
          double l = sqrt((a * a) + (b * b));

          // caveat: this is accurate only on the Equator
          if ((l * 60. * 1852.) < (.25 * 1852.)) {
            NavObj_dB::GetInstance().DeleteRoutePoint(pr);
            pSelect->DeleteSelectablePoint(pr, SELTYPE_ROUTEPOINT);
            delete pr;
            break;
          }
        }
      }

      wxString name = ocpn::toUsrDateTimeFormat(now);
      name.Prepend(_("Anchorage created "));
      RoutePoint *pWP =
          new RoutePoint(gLat, gLon, _T("anchorage"), name, _T(""));
      pWP->m_bShowName = false;
      pWP->m_bIsolatedMark = true;

      NavObj_dB::GetInstance().InsertRoutePoint(pWP);
    }
  }

  if (gFrame->GetPrimaryCanvas()->GetpCurrentStack()) {
    g_restore_stackindex =
        gFrame->GetPrimaryCanvas()->GetpCurrentStack()->CurrentStackEntry;
    g_restore_dbindex = gFrame->GetPrimaryCanvas()
                            ->GetpCurrentStack()
                            ->GetCurrentEntrydbIndex();
    if (gFrame->GetPrimaryCanvas() &&
        gFrame->GetPrimaryCanvas()->GetQuiltMode())
      g_restore_dbindex =
          gFrame->GetPrimaryCanvas()->GetQuiltReferenceChartIndex();
  }

  if (g_MainToolbar) {
    wxPoint tbp_incanvas = g_MainToolbar->GetToolbarPosition();
    g_maintoolbar_x = tbp_incanvas.x;
    g_maintoolbar_y = tbp_incanvas.y;
    g_maintoolbar_orient = g_MainToolbar->GetOrient();
  }

  if (g_iENCToolbar) {
    wxPoint tbp_incanvas = g_iENCToolbar->GetToolbarPosition();
    g_iENCToolbarPosY = tbp_incanvas.y;
    g_iENCToolbarPosX = tbp_incanvas.x;
  }

  pConfig->UpdateSettings();
  pConfig->Flush();

  delete pConfig;  // All done
  pConfig = NULL;
  InitBaseConfig(0);

  // Close the navobj database
  NavObj_dB::GetInstance().Close();

  wxLogMessage(_T("doAndroidPersistShutdownState() finished."));
  qDebug() << "doAndroidPersistShutdownState() finished.";

  wxLogMessage(_T("Closing logfile."));

  wxLog::FlushActive();
  g_Platform->CloseLogFile();

  return;
}

extern "C" {
JNIEXPORT int JNICALL
Java_org_opencpn_OCPNNativeLib_ScheduleCleanExit(JNIEnv *env, jobject obj) {
  qDebug() << "Java_org_opencpn_OCPNNativeLib_ScheduleCleanExit";
  wxCommandEvent evt(wxEVT_COMMAND_MENU_SELECTED);
  evt.SetId(SCHEDULED_EVENT_CLEAN_EXIT);
  if (g_androidUtilHandler) {
    g_androidUtilHandler->AddPendingEvent(evt);
  }

  return 1;
}
}

void DoImportGPX() {
  //  Look for importable GPX files
  wxString import_dir = g_androidGetFilesDirs0;
  import_dir += "/import";
  wxArrayString file_list;
  wxDir::GetAllFiles(import_dir, &file_list);
  for (size_t i = 0; i < file_list.GetCount(); i++) {
    wxFileName fn(file_list[i]);
    if ((fn.GetExt().IsSameAs("GPX") || fn.GetExt().IsSameAs("gpx"))) {
      // Query the user
      wxString msg(_("Import GPX file:"));
      msg += "        \n";
      msg += fn.GetFullName();
      if (androidShowSimpleYesNoDialog("OpenCPN", msg.ToStdString())) {
        NavObjectCollection1 *pSet = new NavObjectCollection1;
        if (pSet->load_file(fn.GetFullPath().fn_str()).status !=
            pugi::xml_parse_status::status_ok) {
          wxLogMessage("Error loading GPX file " + fn.GetFullPath());
          pSet->reset();
          delete pSet;
        } else {
          int wpt_dups;
          pSet->LoadAllGPXObjects(
              !pSet->IsOpenCPN(),
              wpt_dups);  // Import with full visibility of names and objects
          delete pSet;
          ::wxRemoveFile(fn.GetFullPath());
        }
      }
    }
  }
}

void CheckMigrateCharts() {
  qDebug() << "CheckMigrateCharts";
  if (g_Android_SDK_Version < 30)  // Only on Android/11 +
    return;

  // Scan the config file chart directory array.
  wxArrayString chartDirs =
      GetConfigChartDirectories();  // GetChartDirArrayString();
  wxArrayString migrateDirs;
  qDebug() << chartDirs.GetCount();

  for (unsigned int i = 0; i < chartDirs.GetCount(); i++) {
    qDebug() << chartDirs[i].mb_str();

    bool bOK = false;
    if (chartDirs[i].StartsWith(g_androidGetFilesDirs0))
      bOK = true;

    else if (!g_androidGetFilesDirs1.StartsWith("?")) {
      if (chartDirs[i].StartsWith(g_androidGetFilesDirs1)) bOK = true;
    }
    if (!bOK) {
      migrateDirs.Add(chartDirs[i]);
    }
  }

  if (!migrateDirs.GetCount()) return;

  // Run the chart migration assistant

  // Force access to correct home directory, as a hint....
  pInit_Chart_Dir->Clear();

  g_migrateDialog = new MigrateAssistantDialog(gFrame, false);
  g_migrateDialog->SetSize(gFrame->GetSize());
  g_migrateDialog->Centre();
  g_migrateDialog->Raise();
  g_migrateDialog->ShowModal();
}

wxString androidGetDownloadDirectory() { return g_androidDownloadDirectory; }

wxString androidGetDocumentsDirectory() { return g_androidDocumentsDirectory; }

wxString WrapText(wxWindow *win, const wxString &text, int widthMax) {
  class HardBreakWrapper : public wxTextWrapper {
  public:
    HardBreakWrapper(wxWindow *win, const wxString &text, int widthMax) {
      Wrap(win, text, widthMax);
    }
    wxString const &GetWrapped() const { return m_wrapped; }

  protected:
    virtual void OnOutputLine(const wxString &line) { m_wrapped += line; }
    virtual void OnNewLine() { m_wrapped += '\n'; }

  private:
    wxString m_wrapped;
  };
  HardBreakWrapper wrapper(win, text, widthMax);
  return wrapper.GetWrapped();
}

///////////////////////////////////////////////////////////////////////////////
/// Class MigrateAssistantDialog Implementation
///////////////////////////////////////////////////////////////////////////////

BEGIN_EVENT_TABLE(MigrateAssistantDialog, wxDialog)
EVT_BUTTON(ID_MIGRATE_CANCEL, MigrateAssistantDialog::OnMigrateCancelClick)
EVT_BUTTON(ID_MIGRATE_OK, MigrateAssistantDialog::OnMigrateOKClick)
EVT_BUTTON(ID_MIGRATE_START, MigrateAssistantDialog::OnMigrateClick)
EVT_BUTTON(ID_MIGRATE_CONTINUE, MigrateAssistantDialog::OnMigrate1Click)
EVT_TIMER(MIGRATION_STATUS_TIMER, MigrateAssistantDialog::onTimerEvent)
END_EVENT_TABLE()

MigrateAssistantDialog::MigrateAssistantDialog(wxWindow *parent, bool bskipScan,
                                               wxWindowID id,
                                               const wxString &caption,
                                               const wxPoint &pos,
                                               const wxSize &size, long style)
    : wxDialog(parent, id, caption, pos, size,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
  m_Status = "";
  m_permissionResult = "";
  m_bsdcard = false;
  m_radioSDCard = 0;
  m_bskipScan = bskipScan;

  m_statusTimer.SetOwner(this, MIGRATION_STATUS_TIMER);

  wxFont *qFont = OCPNGetFont(_("Dialog"));
  SetFont(*qFont);

  CreateControls();
  GetSizer()->SetSizeHints(this);
  Centre();
}

MigrateAssistantDialog::~MigrateAssistantDialog(void) {}

void MigrateAssistantDialog::CreateControls(void) {
  wxBoxSizer *mainSizer = new wxBoxSizer(wxVERTICAL);
  SetSizer(mainSizer);

  wxStaticBox *mmsiBox = new wxStaticBox(
      this, wxID_ANY, _("OpenCPN for Android Migration Assistant"));

  wxStaticBoxSizer *infoSizer = new wxStaticBoxSizer(mmsiBox, wxVERTICAL);
  mainSizer->Add(infoSizer, 0, wxEXPAND | wxALL, 5);
  m_infoText = NULL;

  if (!m_bskipScan) {
    // Scan the  chart directory array from the config file.
    wxArrayString chartDirs = GetConfigChartDirectories();

    for (unsigned int i = 0; i < chartDirs.GetCount(); i++) {
      bool bOK = false;
      if (chartDirs[i].StartsWith(g_androidGetFilesDirs0))
        bOK = true;

      else if (!g_androidGetFilesDirs1.StartsWith("?")) {
        if (chartDirs[i].StartsWith(g_androidGetFilesDirs1)) bOK = true;
      }
      if (!bOK) {
        m_migrateDirs.Add(chartDirs[i]);
      }
    }
  }

  if (m_migrateDirs.GetCount()) {
    wxString infoText1(
        _("OpenCPN has detected chart folders in your configuration file that "
          "cannot be accessed on this version of Android"));

    wxString infoText1w =
        WrapText(this, infoText1, gFrame->GetSize().x * 95 / 100);

    m_infoText = new wxStaticText(this, wxID_STATIC, infoText1w);

    infoSizer->AddSpacer(1 * GetCharWidth());
    infoSizer->Add(m_infoText, 0, wxALIGN_LEFT | wxLEFT | wxRIGHT | wxTOP, 10);
    infoSizer->AddSpacer(1 * GetCharWidth());

    wxString dirsMsg;

    for (unsigned int i = 0; i < m_migrateDirs.GetCount(); i++) {
      dirsMsg += wxString("     ");
      dirsMsg += m_migrateDirs[i];
      dirsMsg += wxString("\n");
    }
    // dirsMsg += wxString("\n");

    m_infoDirs = new wxStaticText(this, wxID_STATIC, dirsMsg);

    infoSizer->Add(m_infoDirs, 0, wxALIGN_LEFT | wxLEFT | wxRIGHT | wxTOP, 10);

    wxString migrateMsg1 =
        _("OpenCPN can copy these chart folders to a suitable location, if "
          "desired.");
    migrateMsg1 += "\n\n";
    migrateMsg1 +=
        _("To proceed with chart folder migration, choose the chart source "
          "folder, and follow the instructions given.");

    wxString migrateMsg1w =
        WrapText(this, migrateMsg1, gFrame->GetSize().x * 95 / 100);

    m_migrateStep1 = new wxStaticText(this, wxID_STATIC, migrateMsg1w);
    infoSizer->Add(m_migrateStep1, 0, wxALIGN_LEFT | wxLEFT | wxRIGHT | wxTOP,
                   10);

  } else {
    wxString migrateMsg1 =
        _("Some chart folders may be inaccessible to OpenCPN on this version "
          "of Android. ");
    migrateMsg1 +=
        _("OpenCPN can copy these chart folders to a suitable location, if "
          "desired.");
    migrateMsg1 += "\n\n";
    migrateMsg1 +=
        _("To proceed with chart folder migration, choose the chart source "
          "folder, and follow the instructions given.");

    wxString migrateMsg1w =
        WrapText(this, migrateMsg1, gFrame->GetSize().x * 9 / 10);

    m_migrateStep1 = new wxStaticText(this, wxID_STATIC, migrateMsg1w);
    infoSizer->Add(m_migrateStep1, 0, wxALIGN_LEFT | wxLEFT | wxRIGHT | wxTOP,
                   10);
  }

  mainSizer->AddSpacer(1 * GetCharWidth());

  // Is SDCard available?
  if (!g_androidGetFilesDirs1.StartsWith("?")) {
    wxStaticBoxSizer *sourceSizer = new wxStaticBoxSizer(
        new wxStaticBox(this, wxID_ANY, _("Migrate destination")), wxVERTICAL);
    mainSizer->Add(sourceSizer, 0, wxEXPAND | wxALL, 5);
    mainSizer->AddSpacer(2 * GetCharWidth());

    m_radioInternal =
        new wxRadioButton(this, wxID_ANY, _("OpenCPN Internal Storage"),
                          wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    sourceSizer->Add(m_radioInternal, 0,
                     /*wxEXPAND |*/ wxALL | wxALIGN_CENTER_HORIZONTAL, 5);

    m_radioSDCard =
        new wxRadioButton(this, wxID_ANY, _("OpenCPN SDCard Storage"),
                          wxDefaultPosition, wxDefaultSize);
    sourceSizer->Add(m_radioSDCard, 0,
                     /*wxEXPAND |*/ wxALL | wxALIGN_CENTER_HORIZONTAL, 5);

    m_radioInternal->SetValue(true);
  }

  // control buttons
  m_migrateButton =
      new wxButton(this, ID_MIGRATE_START, _("Choose chart source folder."));
  mainSizer->Add(m_migrateButton, 0, wxEXPAND | wxALL, 5);

  // mainSizer->AddSpacer( 1 * GetCharWidth());

  statusSizer = new wxStaticBoxSizer(
      new wxStaticBox(this, wxID_ANY, _("Status")), wxVERTICAL);
  mainSizer->Add(statusSizer, 0, wxEXPAND | wxALL, 5);

  m_ipGauge = new InProgressIndicator(
      this, wxID_ANY, 100, wxDefaultPosition,
      wxSize(gFrame->GetSize().x * 8 / 10, gFrame->GetCharHeight() * 2));
  statusSizer->Add(m_ipGauge, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 5);

  mainSizer->AddSpacer(1 * GetCharWidth());

  m_statusText = new wxStaticText(this, wxID_STATIC, m_Status);
  statusSizer->Add(m_statusText, 0, wxEXPAND | wxALL, 5);

  GetSizer()->Hide(statusSizer);

  wxBoxSizer *btnSizer = new wxBoxSizer(wxHORIZONTAL);
  mainSizer->Add(btnSizer, 0, wxALIGN_RIGHT | wxALL, 5);
  m_CancelButton = new wxButton(this, ID_MIGRATE_CANCEL, _("Cancel"));
  m_CancelButton->SetDefault();
  btnSizer->Add(m_CancelButton, 0, wxALIGN_CENTER_VERTICAL | wxALL, 5);

  m_OKButton = new wxButton(this, ID_MIGRATE_OK, _("OK"));
  btnSizer->Add(m_OKButton, 0, wxALIGN_CENTER_VERTICAL | wxALL, 5);
  m_OKButton->Hide();
}

void MigrateAssistantDialog::OnMigrateCancelClick(wxCommandEvent &event) {
  m_statusTimer.Stop();
  wxString result =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "CANCEL_MIGRATION"));

  EndModal(wxID_CANCEL);
}

void MigrateAssistantDialog::OnMigrateOKClick(wxCommandEvent &event) {
  EndModal(wxID_OK);
}

void MigrateAssistantDialog::OnMigrateClick(wxCommandEvent &event) {
  wxString clickText1(_(
      "On the next page, find and choose the root folder containing chart files to migrate\n\n\
Example: /storage/emulated/0/Charts\n\n"));
  clickText1 += _("This entire folder will be migrated.\n");
  clickText1 += _("Proceed?");

  if (wxID_OK == OCPNMessageBox(NULL, clickText1,
                                _("OpenCPN for Android Migration Assistant"),
                                wxOK | wxCANCEL)) {
    if (m_infoText) m_infoText->Hide();
    m_migrateStep1->Hide();
    GetSizer()->Show(statusSizer);
    Layout();

    if (g_androidUtilHandler) {
      m_Status = _("Waiting for permission grant....");
      setStatus(m_Status);

      g_androidUtilHandler->m_eventTimer.Stop();
      g_androidUtilHandler->m_migratePermissionSetDone = false;

      wxString activityResult =
          AndroidBridge::GetInstance().Call(MakeCommand(0, "MIGRATE_SETUP"));

      if (activityResult == _T("OK")) {
        // qDebug() << "Migrate Result1 OK, enabling timer wait";
        g_androidUtilHandler->m_action = ACTION_MIGRATE_SAF_PERMISSION_END;
        g_androidUtilHandler->m_eventTimer.Start(1000, wxTIMER_CONTINUOUS);
      }
    }
  }
}

void MigrateAssistantDialog::OnMigrate1Click(wxCommandEvent &event) {
  // Construct the migration arguments

  // Destination is either internal, or SDCard, if available
  if (!m_bsdcard)
    m_migrateDestinationFolder = g_androidGetFilesDirs0 + "/Charts";
  else
    m_migrateDestinationFolder = g_androidGetFilesDirs1 + "/Charts";

  qDebug() << "m_migrateSourceFolder" << m_migrateSourceFolder.mb_str();
  qDebug() << "m_migrateDestinationFolder"
           << m_migrateDestinationFolder.mb_str();

  wxString activityResult;
  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "MIGRATE_FOLDER", "source", m_migrateSourceFolder,
                  "destination", m_migrateDestinationFolder));

  m_Status = _("Migration started...");
  setStatus(m_Status);

  m_statusTimer.Start(500, wxTIMER_CONTINUOUS);
  m_ipGauge->Show();
  Layout();
}

void MigrateAssistantDialog::onPermissionGranted(wxString result) {
  m_permissionResult = result;
  qDebug() << "onPermissionGranted " << result.mb_str();
  if (result.StartsWith("file")) {
    m_migrateSourceFolder = result.Mid(5);

    m_Status = _("Permission granted to ");
    m_Status += m_migrateSourceFolder;
    setStatus(m_Status);

    // Carry on to the next step
    m_migrateButton->Hide();
    Layout();

    // Capture the destination
    if (m_radioSDCard) m_bsdcard = m_radioSDCard->GetValue();

    wxString clickText2(
        _("OpenCPN has obtained temporary permission to access the selected "
          "chart folders."));
    clickText2 += "\n\n";
    clickText2 += _("Chart migration is ready to proceed.");
    clickText2 += "\n\n";
    clickText2 += _("Source: ");
    clickText2 += m_migrateSourceFolder;
    clickText2 += "\n\n";
    if (!m_bsdcard)
      clickText2 += _("Destination: OpenCPN Internal Storage");
    else
      clickText2 += _("Destination: OpenCPN SDCard Storage");
    clickText2 += "\n\n";
    clickText2 += _("Migrate charts now?");

    if (wxID_OK == OCPNMessageBox(NULL, clickText2,
                                  _("OpenCPN for Android Migration Assistant"),
                                  wxOK | wxCANCEL)) {
      wxCommandEvent evt(wxEVT_BUTTON);
      evt.SetId(ID_MIGRATE_CONTINUE);
      AddPendingEvent(evt);
    } else {
      m_Status = "";
      setStatus(m_Status);

      m_migrateButton->Show();
      Layout();
    }
  } else {
    m_Status = "";
    setStatus(m_Status);
  }
}

void MigrateAssistantDialog::onTimerEvent(wxTimerEvent &event) {
  // Get and show the current status from Java upstream
  qDebug() << "Migration: onTimerEvent";

  wxString m_Status =
      AndroidBridge::GetInstance().Call(MakeCommand(0, "GET_MIGRATE_STATUS"));

  setStatus(m_Status);

  if (m_Status.StartsWith("Counting")) m_ipGauge->Pulse();

  if (m_Status.StartsWith("Migrating")) {
    wxString prog = m_Status.Mid(10);
    // qDebug() << prog.mb_str();
    wxString np = prog.BeforeFirst('/');
    // qDebug() << np.mb_str();
    wxString np1 = prog.AfterFirst('/');
    wxString np2 = np1.BeforeFirst(';');
    // qDebug() << np2.mb_str();

    long i, n;
    np.ToLong(&i);
    np2.ToLong(&n);
    if (m_ipGauge->GetRange() != n) m_ipGauge->SetRange(n);
    m_ipGauge->SetValue(i);
  }

  // Finished?
  if (m_Status.Contains("Migration complete")) {
    m_statusTimer.Stop();

    wxString clickText3(_("Chart migration is finished."));
    clickText3 += "\n\n";
    clickText3 += _("Migrated chart folders are now accessible to OpenCPN.");
    clickText3 += "\n";
    clickText3 +=
        _("You may need to adjust your chart folders further, to accommodate "
          "individual chart groups");
    clickText3 += "\n\n";
    clickText3 += _("OpenCPN will now restart to apply changes.");

    if (wxID_OK == OCPNMessageBox(NULL, clickText3,
                                  _("OpenCPN for Android Migration Assistant"),
                                  wxOK)) {
      FinishMigration();
    }
  }
}

wxArrayString GetConfigChartDirectories() {
  wxArrayString rv;
  pConfig->SetPath(_T ( "/ChartDirectories" ));
  int iDirMax = pConfig->GetNumberOfEntries();
  if (iDirMax) {
    wxString str, val;
    long dummy;
    bool bCont = pConfig->GetFirstEntry(str, dummy);
    while (bCont) {
      pConfig->Read(str, &val);  // Get a Directory name
      rv.Add(val.BeforeFirst('^'));
      bCont = pConfig->GetNextEntry(str, dummy);
    }
  }

  return rv;
}

void MigrateAssistantDialog::FinishMigration() {
  m_Status = _("Finishing migration");
  setStatus(m_Status);

  // Craft the migrated (destination) folder

  qDebug() << "m_migrateSourceFolder " << m_migrateSourceFolder.mb_str();
  qDebug() << "m_migrateDestinationFolder "
           << m_migrateDestinationFolder.mb_str();

  // Edit the config file, removing old inaccessible folders,
  // and adding migrated folders.

  wxArrayString finalArray;
  wxArrayString chartDirs =
      GetConfigChartDirectories();  // ChartData->GetChartDirArrayString();
  for (unsigned int i = 0; i < chartDirs.GetCount(); i++) {
    // qDebug() << "Checking: " << chartDirs[i].mb_str();

    // Leave the OK folders
    bool bOK = false;
    if (chartDirs[i].StartsWith(g_androidGetFilesDirs0))
      bOK = true;

    else if (!g_androidGetFilesDirs1.StartsWith("?")) {
      if (chartDirs[i].StartsWith(g_androidGetFilesDirs1)) bOK = true;
    }

    // Check inaccessible folders to see if they were (part of) the migration
    if (!bOK) {
      if (!chartDirs[i].StartsWith(
              m_migrateSourceFolder))  // not part of migration
        bOK = true;                    // so, keep it.
                                       // To be migrated on next round
    }

    if (bOK) {
      // qDebug() << "Add: " << chartDirs[i].mb_str();
      finalArray.Add(chartDirs[i]);
    }
  }

  finalArray.Add(m_migrateDestinationFolder + "/MigratedCharts");

#if 0
    // Now manage the migrate folder
    // OCPN works faster if the chart dirs are at fine granularity
    // This is due to the expense of traversing a very deep directory tree.
    // If the migrated directory contains only subdirectories, and no files,
    //  then add the subdirs to the chart dir array.

    wxString migratedFolder = m_migrateDestinationFolder + "/MigratedCharts/";

    // If the migrate source is a shallow(single dir) copy,
    //  and it happens that the full path contains a folder that is already in the destination tree:
    //  Example:  source: /storage/xxxx-yyyy/Charts/ENC/R7
    //            destination" {internal}/files/Charts/MigratedCharts/Charts
    //   If destination already contains .../ENC
    //   then the migration would have merged the current contents.
    // In this case, we need to determine the actual migrated folder

    wxFileName fn(m_migrateSourceFolder);
    migratedFolder += fn.GetName();
    qDebug() << "migratedFolder " << migratedFolder.mb_str();

    wxDir migratedDir(migratedFolder + "/");
    if (migratedDir.HasFiles()){
      qDebug() << "Add A";
      finalArray.Add(migratedFolder);
    }
    else {
      qDebug() << "Add CSD";

      if (migratedDir.HasSubDirs())
      {
        qDebug() << "Add SD";
        wxArrayString children;
        DIR *dir;
        struct dirent *ent;
        if ((dir = opendir (migratedFolder.c_str())) != NULL) {
          while ((ent = readdir (dir)) != NULL) {
            wxString sent(ent->d_name);
            qDebug() << "sent: " << sent.mb_str();
            if (!sent.StartsWith('.')){
              wxString dirToAdd = migratedFolder + "/" + sent;
              children.Add( wxString(dirToAdd));
            }
          }
          closedir (dir);
        }

        for (unsigned int j=0 ; j < children.GetCount() ; j++){
          qDebug() << "Child: " << children[j].mb_str();
          if(wxFileName::DirExists(children[j])){
            qDebug() << "ChildDir: " << children[j].mb_str();
            qDebug() << "Add B";
            finalArray.Add(children[j]);
          }
        }
      }
    }

#endif
  for (unsigned int j = 0; j < finalArray.GetCount(); j++) {
    qDebug() << "finalEntry: " << finalArray[j].mb_str();
  }

  // Now delete and replace the chart directory list in the config file
  wxRemoveFile(ChartListFileName);

  pConfig->SetPath(_T ( "/ChartDirectories" ));
  pConfig->DeleteGroup(_T ( "/ChartDirectories" ));

  pConfig->SetPath(_T ( "/ChartDirectories" ));
  for (int iDir = 0; iDir < finalArray.GetCount(); iDir++) {
    wxString dirn = finalArray[iDir];
    dirn.Append(_T("^"));

    wxString str_buf;
    str_buf.Printf(_T ( "ChartDir%d" ), iDir + 1);
    pConfig->Write(str_buf, dirn);
  }
  pConfig->Flush();

  // Restart
  wxString result = AndroidBridge::GetInstance().Call(
      MakeCommand(0, "RESTART_AFTER_MIGRATE"));
}

BEGIN_EVENT_TABLE(InProgressIndicator, wxGauge)
EVT_TIMER(4356, InProgressIndicator::OnTimer)
END_EVENT_TABLE()

InProgressIndicator::InProgressIndicator() {}

InProgressIndicator::InProgressIndicator(wxWindow *parent, wxWindowID id,
                                         int range, const wxPoint &pos,
                                         const wxSize &size, long style,
                                         const wxValidator &validator,
                                         const wxString &name) {
  wxGauge::Create(parent, id, range, pos, size, style, validator, name);

  m_timer.SetOwner(this, 4356);

  SetValue(0);
  m_bAlive = false;
}

InProgressIndicator::~InProgressIndicator() { Stop(); }

void InProgressIndicator::OnTimer(wxTimerEvent &evt) {
  if (m_bAlive) Pulse();
}

void InProgressIndicator::Start() {
  m_bAlive = true;
  m_timer.Start(50);
}

void InProgressIndicator::Stop() {
  m_bAlive = false;
  SetValue(0);
  m_timer.Stop();
}
