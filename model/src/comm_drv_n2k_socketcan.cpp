/***************************************************************************
 *   Copyright (C) 2022 by David Register                                  *
 *   Copyright (C) 2022 Alec Leamas                                        *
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
 * Implement comm_drv_socketcan.h -- socketcan driver.
 */

#if !defined(__linux__) || defined(__ANDROID__)
#error "This file can only be compiled on Linux"
#endif

#include "config.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>
#include <future>

#include <net/if.h>
#include <serial/serial.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <wx/config.h>
#include <wx/log.h>
#include <wx/string.h>
#include <wx/utils.h>
#include <wx/thread.h>

#include "model/comm_can_util.h"
#include "model/comm_drv_n2k_socketcan.h"
#include "model/comm_drv_registry.h"
#include "model/comm_navmsg_bus.h"
#include "model/config_vars.h"

#define DEFAULT_N2K_SOURCE_ADDRESS 72

wxDEFINE_EVENT(EVT_N2K_59904, ObservedEvt);

static const int kNotFound = -1;

/// Read timeout in worker main loop (seconds)
static const int kSocketTimeoutSeconds = 2;

typedef struct can_frame CanFrame;

class CommDriverN2KSocketCanImpl;  // fwd
using namespace std::literals::chrono_literals;

/**
 * Manages reading the N2K data stream provided by some N2K gateways from the
 * declared serial port.
 *
 * Commonly used raw format is actually inherited from an old paketizing format:
 * <10><02><application data><CRC (1)><10><03>
 *
 * Actisense application data, from NGT-1 to PC
 * <data code=93><length (1)><priority (1)><PGN (3)><destination(1)><source
 * (1)><time (4)><len (1)><data (len)>
 *
 * As applied to a real application data element, after extraction from packet
 * format: 93 13 02 01 F8 01 FF 01 76 C2 52 00 08 08 70 EB 14 E8 8E 52 D2 BB 10
 *
 * length (1):      0x13
 * priority (1);    0x02
 * PGN (3):         0x01 0xF8 0x01
 * destination(1):  0xFF
 * source (1):      0x01
 * time (4):        0x76 0xC2 0x52 0x00
 * len (1):         0x08
 * data (len):      08 70 EB 14 E8 8E 52 D2
 * packet CRC:      0xBB
 */
class Worker {
public:
  Worker(CommDriverN2KSocketCAN* parent, const wxString& PortName);

  bool StartThread();
  void StopThread();
  int GetSocket() { return m_socket; }

private:
  void Entry();

  void ThreadMessage(const std::string& msg, wxLogLevel l = wxLOG_Message);

  int InitSocket(const std::string port_name);
  void SocketMessage(const std::string& msg, const std::string& device);
  void HandleInput(CanFrame frame);
  void ProcessRxMessages(std::shared_ptr<const Nmea2000Msg> n2k_msg);

  std::vector<unsigned char> PushCompleteMsg(const CanHeader header,
                                             int position,
                                             const CanFrame frame);
  std::vector<unsigned char> PushFastMsgFragment(const CanHeader& header,
                                                 int position);

  CommDriverN2KSocketCanImpl* const m_parent_driver;
  const wxString m_port_name;
  std::atomic<int> m_run_flag;
  FastMessageMap fast_messages;
  int m_socket;
};

/** Local driver implementation, not visible outside this file.*/
class CommDriverN2KSocketCanImpl : public CommDriverN2KSocketCAN {
  friend class Worker;

public:
  CommDriverN2KSocketCanImpl(const ConnectionParams* p, DriverListener& l)
      : CommDriverN2KSocketCAN(p, l),
        m_worker(this, p->socketCAN_port),
        m_source_address(-1),
        m_last_TX_sequence(0) {
    SetN2K_Name();
    Open();
  }

  ~CommDriverN2KSocketCanImpl() { Close(); }

  bool Open();
  void Close();
  void SetN2K_Name();

  bool SendMessage(std::shared_ptr<const NavMsg> msg,
                   std::shared_ptr<const NavAddr> addr);

  int DoAddressClaim();
  bool SendAddressClaim(int proposed_source_address);
  bool SendProductInfo();

  Worker& GetWorker() { return m_worker; }
  void UpdateAttrCanAddress();

private:
  N2kName node_name;
  Worker m_worker;
  int m_source_address;
  int m_last_TX_sequence;
  std::future<int> m_AddressClaimFuture;
  wxMutex m_TX_mutex;
  /** Resolved once at construction, read-only afterwards. */
  N2kIdentity m_identity;

  ObservableListener listener_N2K_59904;
  bool HandleN2K_59904(std::shared_ptr<const Nmea2000Msg> n2k_msg);
};

// Static CommDriverN2KSocketCAN factory implementation.

std::unique_ptr<CommDriverN2KSocketCAN> CommDriverN2KSocketCAN::Create(
    const ConnectionParams* params, DriverListener& listener) {
  return std::unique_ptr<CommDriverN2KSocketCAN>(
      new CommDriverN2KSocketCanImpl(params, listener));
}

// CommDriverN2KSocketCanImpl implementation

// NMEA 2000 identity

/** Config section holding optional overrides of the bus identity. */
static const char* const kIdentitySection = "/Settings/NMEA2000";

// Values used when the config does not provide one.
static const int kDefaultManufacturerCode = 2046;
static const int kDefaultDeviceFunction = 130;  // Display
static const int kDefaultDeviceClass = 120;     // Display
static const int kDefaultIndustryGroup = 4;     // Marine
static const int kDefaultN2kVersion = 2100;
static const int kDefaultProductCode = 1772;

/** Size of each string field in PGN 126996. */
static const size_t kProductInfoStringLen = 32;

/**
 * Read an identity key as printable ASCII, at most kProductInfoStringLen
 * characters. Return an empty string if the key is missing or empty.
 */
static std::string ReadIdentityString(wxConfigBase* config, const char* key) {
  if (!config) return "";
  wxString value;
  if (!config->Read(wxString(kIdentitySection) + "/" + key, &value)) return "";
  value.Trim().Trim(false);
  const wxScopedCharBuffer utf8 = value.ToUTF8();
  std::string str(utf8.data(), utf8.length());
  for (auto& ch : str) {
    if (ch < 0x20 || ch > 0x7e) ch = '?';
  }
  if (str.size() > kProductInfoStringLen) {
    wxLogWarning("NMEA2000 config: %s is longer than %d characters, truncated",
                 key, static_cast<int>(kProductInfoStringLen));
    str.resize(kProductInfoStringLen);
  }
  return str;
}

/**
 * Read an identity key as a number in the range [min, max]. Return fallback
 * if the key is missing, empty or not a number in that range.
 */
static int ReadIdentityInt(wxConfigBase* config, const char* key, int min,
                           int max, int fallback) {
  const std::string text = ReadIdentityString(config, key);
  if (text.empty()) return fallback;
  long value = 0;
  if (wxString(text).ToLong(&value) && value >= min && value <= max) {
    return static_cast<int>(value);
  }
  wxLogWarning("NMEA2000 config: invalid %s \"%s\", using %d", key,
               text.c_str(), fallback);
  return fallback;
}

/** The 16 bit hash of the hostname used as default unique number. */
static uint32_t HostnameUniqueNumber(const std::string& hostname) {
  uint32_t hash = 0;
  for (const char ch : hostname) {
    const auto c = static_cast<uint32_t>(static_cast<int>(ch));
    hash = hash + (hash << 5) + c + (c << 7);
  }
  return (hash ^ (hash >> 16)) & 0xffff;
}

/** A 21 bit FNV-1a hash of the serial number. */
static uint32_t SerialUniqueNumber(const std::string& serial) {
  uint32_t hash = 2166136261u;
  for (const unsigned char ch : serial) {
    hash ^= ch;
    hash *= 16777619u;
  }
  return (hash ^ (hash >> 21)) & 0x1fffff;
}

N2kIdentity ResolveN2kIdentity(wxConfigBase* config,
                               const std::string& hostname) {
  N2kIdentity identity;

  // Reading a key creates its section if missing, so look first: a config
  // without the section must stay without it.
  if (config && !config->HasGroup(kIdentitySection)) config = nullptr;

  identity.manufacturer_code = ReadIdentityInt(config, "ManufacturerCode", 0,
                                               0x7ff, kDefaultManufacturerCode);
  identity.device_instance =
      ReadIdentityInt(config, "DeviceInstance", 0, 0xff, 0);
  identity.device_function = ReadIdentityInt(config, "DeviceFunction", 0, 0xff,
                                             kDefaultDeviceFunction);
  identity.device_class =
      ReadIdentityInt(config, "DeviceClass", 0, 0x7f, kDefaultDeviceClass);
  identity.system_instance =
      ReadIdentityInt(config, "SystemInstance", 0, 0x0f, 0);
  identity.industry_group =
      ReadIdentityInt(config, "IndustryGroup", 0, 7, kDefaultIndustryGroup);

  identity.n2k_version =
      ReadIdentityInt(config, "NMEA2000Version", 0, 0xffff, kDefaultN2kVersion);
  identity.product_code =
      ReadIdentityInt(config, "ProductCode", 0, 0xffff, kDefaultProductCode);
  identity.certification_level =
      ReadIdentityInt(config, "CertificationLevel", 0, 0xff, 0);
  identity.load_equivalency =
      ReadIdentityInt(config, "LoadEquivalency", 0, 0xff, 0);

  identity.model_id = ReadIdentityString(config, "ModelID");
  if (identity.model_id.empty()) identity.model_id = "OpenCPN";

  identity.software_version = ReadIdentityString(config, "SoftwareVersion");
  if (identity.software_version.empty())
    identity.software_version = PACKAGE_VERSION;

  identity.model_version = ReadIdentityString(config, "ModelVersion");
  if (identity.model_version.empty()) identity.model_version = PACKAGE_VERSION;

  identity.serial_number = ReadIdentityString(config, "SerialNumber");
  if (identity.serial_number.empty()) {
    identity.unique_number = HostnameUniqueNumber(hostname);
    identity.serial_number = std::to_string(identity.unique_number);
  } else {
    identity.unique_number = SerialUniqueNumber(identity.serial_number);
  }
  return identity;
}

N2kName MakeN2kNodeName(const N2kIdentity& identity) {
  N2kName name;
  name.value.Name = 0;
  name.SetManufacturerCode(identity.manufacturer_code);
  name.SetUniqueNumber(identity.unique_number);
  name.SetDeviceInstance(identity.device_instance);
  name.SetDeviceFunction(identity.device_function);
  name.SetDeviceClass(identity.device_class);
  name.SetIndustryGroup(identity.industry_group);
  name.SetSystemInstance(identity.system_instance);
  return name;
}

void CommDriverN2KSocketCanImpl::SetN2K_Name() {
  // The identity is resolved here, once, on the main thread. Every message
  // carrying identity data is built from m_identity.
  m_identity =
      ResolveN2kIdentity(TheBaseConfig(), std::string(g_hostname.mb_str()));
  wxLogMessage(
      "N2K socketCAN identity: manufacturer code %d, unique number %u, "
      "model \"%s\", serial \"%s\"",
      m_identity.manufacturer_code, m_identity.unique_number,
      m_identity.model_id.c_str(), m_identity.serial_number.c_str());

  node_name = MakeN2kNodeName(m_identity);
}

void CommDriverN2KSocketCanImpl::UpdateAttrCanAddress() {
  this->attributes["canAddress"] = std::to_string(m_source_address);
}

bool CommDriverN2KSocketCanImpl::Open() {
  // Start the RX worker thread
  bool bws = m_worker.StartThread();
  return bws;
}

void CommDriverN2KSocketCanImpl::Close() {
  wxLogMessage("Closing N2K socketCAN: %s", m_params.socketCAN_port.c_str());
  m_stats_timer.Stop();
  m_worker.StopThread();
}

bool CommDriverN2KSocketCanImpl::SendAddressClaim(int proposed_source_address) {
  wxMutexLocker lock(m_TX_mutex);

  int socket = GetWorker().GetSocket();

  if (socket < 0) return false;

  CanFrame frame;
  memset(&frame, 0, sizeof(frame));

  uint64_t _pgn = 60928;
  unsigned long canId = BuildCanID(6, proposed_source_address, 255, _pgn);
  frame.can_id = canId | CAN_EFF_FLAG;

  // Load the data
  uint32_t b32_0 = node_name.value.UnicNumberAndManCode;
  memcpy(&frame.data, &b32_0, 4);

  unsigned char b81 = node_name.value.DeviceInstance;
  memcpy(&frame.data[4], &b81, 1);

  b81 = node_name.value.DeviceFunction;
  memcpy(&frame.data[5], &b81, 1);

  b81 = (node_name.value.DeviceClass);
  memcpy(&frame.data[6], &b81, 1);

  b81 = node_name.value.IndustryGroupAndSystemInstance;
  memcpy(&frame.data[7], &b81, 1);

  frame.can_dlc = 8;  // data length

  int sentbytes = write(socket, &frame, sizeof(frame));

  return (sentbytes == 16);
}

/** Append str as a fixed size field of len bytes, padded with 0x00. */
static void AddStr(std::vector<uint8_t>& vec, const std::string& str,
                   size_t len) {
  for (size_t i = 0; i < len; i++) {
    vec.push_back(i < str.size() ? str[i] : 0);
  }
}

std::vector<uint8_t> MakeN2kProductInfoPayload(const N2kIdentity& identity) {
  std::vector<uint8_t> payload;

  payload.push_back(identity.n2k_version & 0xFF);
  payload.push_back(identity.n2k_version >> 8);
  payload.push_back(identity.product_code & 0xFF);
  payload.push_back(identity.product_code >> 8);

  AddStr(payload, identity.model_id, kProductInfoStringLen);
  AddStr(payload, identity.software_version, kProductInfoStringLen);
  AddStr(payload, identity.model_version, kProductInfoStringLen);
  AddStr(payload, identity.serial_number, kProductInfoStringLen);

  payload.push_back(identity.certification_level);
  payload.push_back(identity.load_equivalency);
  return payload;
}

bool CommDriverN2KSocketCanImpl::SendProductInfo() {
  auto payload = MakeN2kProductInfoPayload(m_identity);

  auto dest_addr = std::make_shared<const NavAddr2000>(iface, 255);
  uint64_t _PGN;
  _PGN = 126996;

  auto msg = std::make_shared<const Nmea2000Msg>(_PGN, payload, dest_addr);
  SendMessage(msg, dest_addr);

  return true;
}

bool CommDriverN2KSocketCanImpl::SendMessage(
    std::shared_ptr<const NavMsg> msg, std::shared_ptr<const NavAddr> addr) {
  if (!msg) return false;
  wxMutexLocker lock(m_TX_mutex);

  // Verify claimed address is useable
  if (m_source_address < 0) return false;

  if (m_source_address > 253)  // Could not claim...
    return false;

  int socket = GetWorker().GetSocket();

  if (socket < 0) return false;

  CanFrame frame;
  memset(&frame, 0, sizeof(frame));

  auto msg_n2k = std::dynamic_pointer_cast<const Nmea2000Msg>(msg);
  std::vector<uint8_t> load = msg_n2k->payload;

  uint64_t _pgn = msg_n2k->PGN.pgn;
  auto destination_address = std::static_pointer_cast<const NavAddr2000>(addr);

  unsigned long canId = BuildCanID(msg_n2k->priority, m_source_address,
                                   destination_address->address, _pgn);

  frame.can_id = canId | CAN_EFF_FLAG;

  int sentbytes = 0;

  if (!IsFastMessagePGN(_pgn)) {
    frame.can_dlc = load.size();
    if (load.size() > 0) memcpy(&frame.data, load.data(), load.size());

    sentbytes += write(socket, &frame, sizeof(frame));
  } else {  // Fast Packet
    int sequence = (m_last_TX_sequence + 0x20) & 0xE0;
    m_last_TX_sequence = sequence;
    unsigned char* data_ptr = load.data();
    int n_remaining = load.size();

    // First packet
    frame.can_dlc = 8;
    frame.data[0] = sequence;
    frame.data[1] = load.size();
    int data_len_0 = wxMin(load.size(), 6);
    memcpy(&frame.data[2], load.data(), data_len_0);

    sentbytes += write(socket, &frame, sizeof(frame));

    data_ptr += data_len_0;
    n_remaining -= data_len_0;
    sequence++;

    // The rest of the bytes
    while (n_remaining > 0) {
      wxMilliSleep(10);
      frame.data[0] = sequence;
      int data_len_n = wxMin(n_remaining, 7);
      memcpy(&frame.data[1], data_ptr, data_len_n);

      sentbytes += write(socket, &frame, sizeof(frame));

      data_ptr += data_len_n;
      n_remaining -= data_len_n;
      sequence++;
    }
  }

  DriverStats stats = GetDriverStats();
  stats.tx_count += sentbytes;
  SetDriverStats(stats);

  return true;
}

// CommDriverN2KSocketCAN implementation

CommDriverN2KSocketCAN::CommDriverN2KSocketCAN(const ConnectionParams* params,
                                               DriverListener& listener)
    : CommDriverN2K(params->GetStrippedDSPort()),
      m_params(*params),
      m_listener(listener),
      m_stats_timer(*this, 2s),
      m_ok(false),
      m_portstring(params->GetDSPort()),
      m_baudrate(wxString::Format("%i", params->Baudrate)) {
  this->attributes["canPort"] = params->socketCAN_port.ToStdString();
  this->attributes["canAddress"] = std::to_string(DEFAULT_N2K_SOURCE_ADDRESS);
  this->attributes["userComment"] = params->UserComment.ToStdString();
  this->attributes["ioDirection"] = std::string("IN/OUT");

  m_driver_stats.driver_bus = NavAddr::Bus::N2000;
  m_driver_stats.driver_iface = params->GetStrippedDSPort();
}

CommDriverN2KSocketCAN::~CommDriverN2KSocketCAN() {}

// Worker implementation

Worker::Worker(CommDriverN2KSocketCAN* parent, const wxString& port_name)
    : m_parent_driver(dynamic_cast<CommDriverN2KSocketCanImpl*>(parent)),
      m_port_name(port_name.Clone()),
      m_run_flag(-1),
      m_socket(-1) {
  assert(m_parent_driver != 0);
}

std::vector<unsigned char> Worker::PushCompleteMsg(const CanHeader header,
                                                   int position,
                                                   const CanFrame frame) {
  std::vector<unsigned char> data;
  data.push_back(0x93);
  data.push_back(0x13);
  data.push_back(header.priority);
  data.push_back(header.pgn & 0xFF);
  data.push_back((header.pgn >> 8) & 0xFF);
  data.push_back((header.pgn >> 16) & 0xFF);
  data.push_back(header.destination);
  data.push_back(header.source);
  data.push_back(0xFF);  // FIXME (dave) generate the time fields
  data.push_back(0xFF);
  data.push_back(0xFF);
  data.push_back(0xFF);
  data.push_back(CAN_MAX_DLEN);  // nominally 8
  for (size_t n = 0; n < CAN_MAX_DLEN; n++) data.push_back(frame.data[n]);
  data.push_back(0x55);  // CRC dummy, not checked
  return data;
}

std::vector<unsigned char> Worker::PushFastMsgFragment(const CanHeader& header,
                                                       int position) {
  std::vector<unsigned char> data;
  data.push_back(0x93);
  data.push_back(fast_messages[position].expected_length + 11);
  data.push_back(header.priority);
  data.push_back(header.pgn & 0xFF);
  data.push_back((header.pgn >> 8) & 0xFF);
  data.push_back((header.pgn >> 16) & 0xFF);
  data.push_back(header.destination);
  data.push_back(header.source);
  data.push_back(0xFF);  // FIXME (dave) Could generate the time fields
  data.push_back(0xFF);
  data.push_back(0xFF);
  data.push_back(0xFF);
  data.push_back(fast_messages[position].expected_length);
  for (size_t n = 0; n < fast_messages[position].expected_length; n++)
    data.push_back(fast_messages[position].data[n]);
  data.push_back(0x55);  // CRC dummy
  fast_messages.Remove(position);
  return data;
}

void Worker::ThreadMessage(const std::string& msg, wxLogLevel level) {
  wxLogGeneric(level, wxString(msg.c_str()));
  auto s = std::string("CommDriverN2KSocketCAN: ") + msg;
  CommDriverRegistry::GetInstance().evt_driver_msg.Notify(level, s);
}

void Worker::SocketMessage(const std::string& msg, const std::string& device) {
  std::stringstream ss;
  ss << msg << device << ": " << strerror(errno);
  ThreadMessage(ss.str());
}

/**
 * Initiate can socket
 * @param port_name Name of device, for example "can0" (native) , "slcan0"
 *                  (serial) or "vcan0" (virtual)
 * @return positive socket number or -1 on errors.
 */
int Worker::InitSocket(const std::string port_name) {
  int sock = socket(PF_CAN, SOCK_RAW, CAN_RAW);
  if (sock < 0) {
    SocketMessage("SocketCAN socket create failed: ", port_name);
    return -1;
  }

  // Get the interface index
  struct ifreq if_request;
  strcpy(if_request.ifr_name, port_name.c_str());
  if (ioctl(sock, SIOCGIFINDEX, &if_request) < 0) {
    SocketMessage("SocketCAN ioctl (SIOCGIFINDEX) failed: ", port_name);
    close(sock);
    return -1;
  }

  // Check if interface is UP
  struct sockaddr_can can_address;
  can_address.can_family = AF_CAN;
  can_address.can_ifindex = if_request.ifr_ifindex;
  if (ioctl(sock, SIOCGIFFLAGS, &if_request) < 0) {
    SocketMessage("SocketCAN socket IOCTL (SIOCGIFFLAGS) failed: ", port_name);
    close(sock);
    return -1;
  }
  if (if_request.ifr_flags & IFF_UP) {
    ThreadMessage("socketCan interface is UP");
  } else {
    ThreadMessage("socketCan interface is NOT UP");
    close(sock);
    return -1;
  }

  // Set timeout and bind
  struct timeval tv;
  tv.tv_sec = kSocketTimeoutSeconds;
  tv.tv_usec = 0;
  int r =
      setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof tv);
  if (r < 0) {
    SocketMessage("SocketCAN setsockopt SO_RCVTIMEO failed on device: ",
                  port_name);
    close(sock);
    return -1;
  }
  r = bind(sock, (struct sockaddr*)&can_address, sizeof(can_address));
  if (r < 0) {
    SocketMessage("SocketCAN socket bind() failed: ", port_name);
    close(sock);
    return -1;
  }
  DriverStats stats = m_parent_driver->GetDriverStats();
  stats.available = true;
  m_parent_driver->SetDriverStats(stats);

  return sock;
}

/**
 * Handle a frame. A complete message or last part of a multipart fast
 * message is sent to m_listener, basically making it available to upper
 * layers. Otherwise, the fast message fragment is stored waiting for
 * next fragment.
 */
void Worker::HandleInput(CanFrame frame) {
  int position = -1;
  bool ready = true;

  CanHeader header(frame);
  if (header.IsFastMessage()) {
    position = fast_messages.FindMatchingEntry(header, frame.data[0]);
    if (position == kNotFound) {
      // Not an existing fast message: create new entry and insert first frame
      position = fast_messages.AddNewEntry();
      ready = fast_messages.InsertEntry(header, frame.data, position);
    } else {
      // An existing fast message entry is present, append the frame
      ready = fast_messages.AppendEntry(header, frame.data, position);
    }
  }
  if (ready) {
    std::vector<unsigned char> vec;
    if (position >= 0) {
      // Re-assembled fast message
      vec = PushFastMsgFragment(header, position);
    } else {
      // Single frame message
      vec = PushCompleteMsg(header, position, frame);
    }
    // auto name = N2kName(static_cast<uint64_t>(header.pgn));
    auto src_addr = m_parent_driver->GetAddress(m_parent_driver->node_name);
    auto msg = std::make_shared<const Nmea2000Msg>(header.pgn, vec, src_addr);

    ProcessRxMessages(msg);
    m_parent_driver->m_listener.Notify(std::move(msg));

    DriverStats stats = m_parent_driver->GetDriverStats();
    stats.rx_count += vec.size();
    m_parent_driver->SetDriverStats(stats);
  }
}

/** Worker thread handles some RX messages. */
void Worker::ProcessRxMessages(std::shared_ptr<const Nmea2000Msg> n2k_msg) {
  if (n2k_msg->PGN.pgn == 59904 &&
      (n2k_msg->payload.at(6) == m_parent_driver->m_source_address ||
       n2k_msg->payload.at(6) == 0xff)) {
    unsigned long RequestedPGN = 0;
    RequestedPGN = n2k_msg->payload.at(15) << 16;
    RequestedPGN += n2k_msg->payload.at(14) << 8;
    RequestedPGN += n2k_msg->payload.at(13);

    switch (RequestedPGN) {
      case 60928:
        m_parent_driver->SendAddressClaim(m_parent_driver->m_source_address);
        break;
      case 126996:
        m_parent_driver->SendProductInfo();
        break;
      default:
        break;
    }
  }

  else if (n2k_msg->PGN.pgn == 60928) {
    // Watch for conflicting source address
    if (n2k_msg->payload.at(7) == m_parent_driver->m_source_address) {
      // My name
      uint64_t my_name = m_parent_driver->node_name.GetName();

      // His name
      uint64_t his_name = 0;
      unsigned char* p = (unsigned char*)&his_name;
      for (unsigned int i = 0; i < 8; i++) *p++ = n2k_msg->payload.at(13 + i);

      // Compare literally the NAME values
      if (his_name < my_name) {
        //  I lose, so select a new address
        m_parent_driver->m_source_address++;
        if (m_parent_driver->m_source_address > 253)
          // Could not claim an address
          m_parent_driver->m_source_address = 254;
        m_parent_driver->UpdateAttrCanAddress();
      }

      // Claim the existing or modified address
      m_parent_driver->SendAddressClaim(m_parent_driver->m_source_address);
    }
  }
}

/** Worker thread main function. */
void Worker::Entry() {
  int recvbytes;
  int socket;
  CanFrame frame;

  socket = InitSocket(m_port_name.ToStdString());
  if (socket < 0) {
    std::string msg("SocketCAN socket create failed: ");
    ThreadMessage(msg + m_port_name.ToStdString());
    m_run_flag = -1;
    return;
  }
  m_socket = socket;

  //  Claim our default address
  if (m_parent_driver->SendAddressClaim(DEFAULT_N2K_SOURCE_ADDRESS)) {
    m_parent_driver->m_source_address = DEFAULT_N2K_SOURCE_ADDRESS;
    m_parent_driver->UpdateAttrCanAddress();
  }

  // The main loop
  while (m_run_flag > 0) {
    recvbytes = read(socket, &frame, sizeof(frame));
    if (recvbytes == -1) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) continue;  // timeout

      wxLogWarning("can socket %s: fatal error %s", m_port_name.c_str(),
                   strerror(errno));
      break;
    }
    if (recvbytes != 16) {
      wxLogWarning("can socket %s: bad frame size: %d (ignored)",
                   m_port_name.c_str(), recvbytes);
      sleep(1);
      continue;
    }
    HandleInput(frame);
  }

  // Release the socket on both exit paths, normal stop and fatal read error.
  // Without this each driver teardown strands an open CAN descriptor, and its
  // kernel receive buffer, for the life of the process.
  close(socket);
  m_socket = -1;

  m_run_flag = -1;
  return;
}

bool Worker::StartThread() {
  m_run_flag = 1;
  std::thread t(&Worker::Entry, this);
  t.detach();
  return true;
}

void Worker::StopThread() {
  if (m_run_flag < 0) {
    wxLogMessage("Attempt to stop already dead thread (ignored).");
    return;
  }
  wxLogMessage("Stopping Worker Thread");

  m_run_flag = 0;
  int tsec = 10;
  while ((m_run_flag >= 0) && (tsec--)) wxSleep(1);

  if (m_run_flag < 0)
    wxLogMessage("StopThread: Stopped in %d sec.", 10 - tsec);
  else
    wxLogWarning("StopThread: Not Stopped after 10 sec.");
}
