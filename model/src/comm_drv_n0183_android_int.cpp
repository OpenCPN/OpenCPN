/***************************************************************************
 *   Copyright (C) 2023 by David Register                                  *
 *   Copyright (C) 2023 Alec Leamas                                        *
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
 * Implement comm_drv_n0183_android_int.h -- Android internal Nmea 0183
 * driver.
 */

#include <mutex>
#include <queue>
#include <vector>

// For compilers that support precompilation, includes "wx.h".
#include <wx/wxprec.h>

#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif  // precompiled headers

#include <wx/event.h>
#include <wx/log.h>
#include <wx/string.h>
#include <wx/utils.h>

#include "config.h"
#include "model/comm_drv_n0183_android_int.h"
#include "model/comm_drv_registry.h"
#include "model/comm_navmsg_bus.h"

#ifdef __ANDROID__
#include "androidUTIL.h"
#endif
#ifdef __OCPN__IOS__
// iOS: device GPS, compass and barometer, in the iOS app layer (not in this
// repository).
extern bool androidStartGPS(wxEvtHandler* consumer);
extern bool androidStopGPS();
#endif

typedef enum DS_ENUM_BUFFER_STATE {
  DS_RX_BUFFER_EMPTY,
  DS_RX_BUFFER_FULL
} _DS_ENUM_BUFFER_STATE;

using namespace std::literals::chrono_literals;

class CommDriverN0183AndroidInt;  // fwd

#define MAX_OUT_QUEUE_MESSAGE_LENGTH 100

template <typename T>
class n0183_atomic_queue {
public:
  size_t size() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queque.size();
  }

  bool empty() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queque.empty();
  }

  const T& front() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queque.front();
  }

  void push(const T& value) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_queque.push(value);
  }

  void pop() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_queque.pop();
  }

private:
  std::queue<T> m_queque;
  mutable std::mutex m_mutex;
};

#define OUT_QUEUE_LENGTH 20
#define MAX_OUT_QUEUE_MESSAGE_LENGTH 100

wxDEFINE_EVENT(wxEVT_COMMDRIVER_N0183_ANDROID_INT,
               CommDriverN0183AndroidIntEvent);

CommDriverN0183AndroidIntEvent::CommDriverN0183AndroidIntEvent(
    wxEventType commandType, int id = 0)
    : wxEvent(id, commandType) {};

CommDriverN0183AndroidIntEvent::~CommDriverN0183AndroidIntEvent() {};

void CommDriverN0183AndroidIntEvent::SetPayload(
    std::shared_ptr<std::vector<unsigned char>> data) {
  m_payload = data;
}
std::shared_ptr<std::vector<unsigned char>>
CommDriverN0183AndroidIntEvent::GetPayload() {
  return m_payload;
}

// required for sending with wxPostEvent()
wxEvent* CommDriverN0183AndroidIntEvent::Clone() const {
  CommDriverN0183AndroidIntEvent* newevent =
      new CommDriverN0183AndroidIntEvent(*this);
  newevent->m_payload = this->m_payload;
  return newevent;
};

CommDriverN0183AndroidInt::CommDriverN0183AndroidInt(
    const ConnectionParams* params, DriverListener& listener)
    : CommDriverN0183(NavAddr::Bus::N0183, params->GetStrippedDSPort()),
      m_bok(false),
      m_portstring(params->GetDSPort()),
      m_stats_timer(*this, 2s),
      m_params(*params),
      m_listener(listener) {
  this->attributes["commPort"] = params->serial_port.ToStdString();
  this->attributes["userComment"] = params->user_comment.ToStdString();
  this->attributes["ioDirection"] = PortDirectionToString(params->direction);
  this->attributes["sendApRepeaterData"] =
      params->send_ap_repeater_data ? "true" : "false";

  m_driver_stats.driver_bus = NavAddr::Bus::N0183;
  m_driver_stats.driver_iface = params->GetStrippedDSPort();

  // Prepare the wxEventHandler to accept events from the actual hardware thread
  Bind(wxEVT_COMMDRIVER_N0183_ANDROID_INT,
       &CommDriverN0183AndroidInt::handle_N0183_MSG, this);

  Open();
}

CommDriverN0183AndroidInt::~CommDriverN0183AndroidInt() { Close(); }

bool CommDriverN0183AndroidInt::Open() {
  androidStartGPS(this);
  m_driver_stats.available = true;
  return true;
}

void CommDriverN0183AndroidInt::Close() {
  wxLogMessage(
      wxString::Format("Closing NMEA Driver %s", m_portstring.c_str()));
  m_stats_timer.Stop();

  androidStopGPS();
  m_driver_stats.available = false;

  Unbind(wxEVT_COMMDRIVER_N0183_ANDROID_INT,
         &CommDriverN0183AndroidInt::handle_N0183_MSG, this);
}

bool CommDriverN0183AndroidInt::SendMessage(
    std::shared_ptr<const NavMsg> msg, std::shared_ptr<const NavAddr> addr) {
  return false;
}

void CommDriverN0183AndroidInt::handle_N0183_MSG(
    CommDriverN0183AndroidIntEvent& event) {
  auto p = event.GetPayload();
  std::vector<unsigned char>* payload = p.get();

  m_driver_stats.rx_count += payload->size();

  // Extract the NMEA0183 sentence
  std::string full_sentence = std::string(payload->begin(), payload->end());

  if ((full_sentence[0] == '$') || (full_sentence[0] == '!')) {  // Sanity check
    // notify message listener
    if (m_params.SentencePassesFilter(full_sentence, FILTER_INPUT)) {
      // We notify based on full message, including the Talker ID
      std::string id = full_sentence.substr(1, 5);
      auto msg =
          std::make_shared<const Nmea0183Msg>(id, full_sentence, GetAddress());
      m_listener.Notify(std::move(msg));
    }
  }
}
