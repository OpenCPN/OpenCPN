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
 * Nmea2000 IP network driver
 */

#ifndef _COMMDRIVERN2KNET_H
#define _COMMDRIVERN2KNET_H

#include <chrono>

#ifndef __WXMSW__
#include <sys/socket.h>  // needed for (some) Mac builds
#include <netinet/in.h>
#endif

#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/datetime.h>

#include "model/comm_buffers.h"
#include "model/comm_can_util.h"
#include "model/comm_drv_n2k.h"
#include "model/comm_drv_n2k_net.h"
#include "model/comm_drv_stats.h"
#include "model/conn_params.h"

#ifdef __WXGTK__
// newer versions of glib define its own GSocket, but we unfortunately use this
// name in our own (semi-)public header and so can't change it -- rename glib
// one instead
#define GSocket GlibGSocket
#include <wx/socket.h>
#undef GSocket
#else
#include <wx/socket.h>
#endif

#define RX_BUFFER_SIZE_NET 4096

#define ESCAPE 0x10
#define STARTOFTEXT 0x02
#define ENDOFTEXT 0x03

typedef enum {
  N2KFormat_Undefined = 0,
  N2KFormat_YD_RAW,
  N2KFormat_Actisense_RAW_ASCII,
  N2KFormat_Actisense_N2K_ASCII,
  N2KFormat_Actisense_N2K,
  N2KFormat_Actisense_RAW,
  N2KFormat_Actisense_NGT,
  N2KFormat_SeaSmart,
  N2KFormat_MiniPlex
} N2K_Format;

typedef enum { TX_FORMAT_YDEN = 0, TX_FORMAT_ACTISENSE } GW_TX_FORMAT;

class MrqContainer;           // forward in .cpp file
class CommDriverN2KNetEvent;  // Internal

class CommDriverN2KNet : public CommDriverN2K,
                         public wxEvtHandler,
                         public DriverStatsProvider {
public:
  CommDriverN2KNet();
  CommDriverN2KNet(const ConnectionParams* params, DriverListener& listener);

  ~CommDriverN2KNet() override;

  DriverStats GetDriverStats() const override { return m_driver_stats; }

  void SetListener(DriverListener& l) override {};

  void Open();
  void Close();
  ConnectionParams GetParams() const { return m_params; }

  bool SetOutputSocketOptions(wxSocketBase* tsock);
  void OnServerSocketEvent(wxSocketEvent& event);  // The listener
  void OnTimerSocket(wxTimerEvent& event) { OnTimerSocket(); }
  void OnTimerSocket();
  void OnSocketEvent(wxSocketEvent& event);
  void OpenNetworkGPSD();
  void OpenNetworkTCP(unsigned int addr);
  void OpenNetworkUDP(unsigned int addr);
  void OnSocketReadWatchdogTimer(wxTimerEvent& event);
  void HandleResume();
  bool SendMessage(std::shared_ptr<const NavMsg> msg,
                   std::shared_ptr<const NavAddr> addr) override;
  wxSocketBase* GetSock() const { return m_sock; }

private:
  ConnectionParams m_params;
  DriverListener& m_listener;

  void handle_N2K_MSG(CommDriverN2KNetEvent& event);
  wxString GetNetPort() const { return m_net_port; }
  wxIPV4address GetAddr() const { return m_addr; }
  wxTimer* GetSocketThreadWatchdogTimer() {
    return &m_socketread_watchdog_timer;
  }
  wxTimer* GetSocketTimer() { return &m_socket_timer; }
  void SetSock(wxSocketBase* sock) { m_sock = sock; }
  void SetTSock(wxSocketBase* sock) { m_tsock = sock; }
  wxSocketBase* GetTSock() const { return m_tsock; }
  void SetSockServer(wxSocketServer* sock) { m_socket_server = sock; }
  wxSocketServer* GetSockServer() const { return m_socket_server; }
  void SetMulticast(bool multicast) { m_is_multicast = multicast; }
  bool GetMulticast() const { return m_is_multicast; }

  NetworkProtocol GetProtocol() { return m_net_protocol; }
  void SetBrxConnectEvent(bool event) { m_brx_connect_event = event; }
  bool GetBrxConnectEvent() const { return m_brx_connect_event; }

  void SetConnectTime(wxDateTime time) { m_connect_time = time; }
  wxDateTime GetConnectTime() { return m_connect_time; }

  PortDirection GetPortDirection() const { return m_direction; }
  wxString GetPort() const { return m_portstring; }

  std::vector<unsigned char> PushFastMsgFragment(const CanHeader& header,
                                                 int position);
  std::vector<unsigned char> PushCompleteMsg(const CanHeader& header,
                                             int position,
                                             const can_frame& frame);

  void HandleCanFrameInput(const can_frame& frame);

  ConnectionType GetConnectionType() const { return m_connection_type; }

  bool ChecksumOK(const std::string& sentence);
  void SetOk(bool ok) { m_bok = ok; };

  N2K_Format DetectFormat(const std::vector<unsigned char>& packet);
  bool ProcessActisense_ASCII_RAW(const std::vector<unsigned char>& packet);
  bool ProcessActisense_ASCII_N2K(const std::vector<unsigned char>& packet);
  bool ProcessActisense_N2K(const std::vector<unsigned char>& packet);
  bool ProcessActisense_RAW(const std::vector<unsigned char>& packet);
  bool ProcessActisense_NGT(const std::vector<unsigned char>& packet);
  bool ProcessSeaSmart(const std::vector<unsigned char>& packet);
  bool ProcessMiniPlex(const std::vector<unsigned char>& packet);

  bool SendN2KNetwork(const std::shared_ptr<const Nmea2000Msg>& msg,
                      const std::shared_ptr<const NavAddr2000>& dest_addr);

  std::vector<std::vector<unsigned char>> GetTxVector(
      const std::shared_ptr<const Nmea2000Msg>& msg,
      const std::shared_ptr<const NavAddr2000>& dest_addr);
  bool SendSentenceNetwork(
      const std::vector<std::vector<unsigned char>>& payload);
  bool HandleMgntMsg(uint64_t pgn, const std::vector<unsigned char>& payload);
  bool PrepareForTX();
  std::vector<unsigned char> PrepareLogPayload(
      const std::shared_ptr<const Nmea2000Msg>& msg,
      const std::shared_ptr<const NavAddr2000>& addr);
  void OnProdInfoTimer(wxTimerEvent& ev);

  StatsTimer m_stats_timer;
  DriverStats m_driver_stats;

  wxString m_net_port;
  NetworkProtocol m_net_protocol;
  wxIPV4address m_addr;
  wxSocketBase* m_sock;
  wxSocketBase* m_tsock;
  wxSocketServer* m_socket_server;
  bool m_is_multicast;
  MrqContainer* m_mrq_container;

  int m_txenter;
  int m_dog_value;
  std::string m_sock_buffer;
  wxString m_portstring;
  PortDirection m_direction;
  wxDateTime m_connect_time;
  bool m_brx_connect_event;
  bool m_bchecksumCheck;
  ConnectionType m_connection_type;

  wxTimer m_socket_timer;
  wxTimer m_socketread_watchdog_timer;

  bool m_bok;
  bool m_bInMsg, m_bGotESC, m_bGotSOT;

  CircularBuffer<unsigned char> m_circle;
  unsigned char* rx_buffer;
  std::string m_sentence;

  FastMessageMap* fast_messages;
  N2K_Format m_n2k_format;
  uint8_t m_order;
  char m_TX_flag;
  bool m_TX_available;
  wxTimer m_prodinfo_timer;
  /** Last time PrepareForTX() sent the PGN 126996 broadcast request. */
  std::chrono::steady_clock::time_point m_prodinfo_request_time;
  /** Minimum time until the next PGN 126996 request, doubled each time. */
  std::chrono::steady_clock::duration m_prodinfo_request_interval;
  int m_detect_count;  //  should we invoke DetectFormat?

  obs::Listener resume_listener;

  DECLARE_EVENT_TABLE()
};

#endif
