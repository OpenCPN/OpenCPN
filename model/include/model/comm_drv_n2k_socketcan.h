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
 * Low-level driver for socketcan devices (linux only).
 */

#ifndef _COMMDRIVERN2KSOCKETCAN_H
#define _COMMDRIVERN2KSOCKETCAN_H

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "model/comm_drv_n2k.h"
#include "model/comm_drv_stats.h"
#include "model/comm_navmsg.h"
#include "model/conn_params.h"

class wxConfigBase;

/**
 * The identity a node announces on the NMEA 2000 bus in PGN 60928 (ISO
 * Address Claim) and PGN 126996 (Product Information).
 */
struct N2kIdentity {
  int manufacturer_code;         ///< 11 bits, assigned by NMEA.
  uint32_t unique_number;        ///< 21 bits, tells units of one maker apart.
  int device_instance;           ///< 8 bits, NAME device instance.
  int device_function;           ///< 8 bits, NAME device function.
  int device_class;              ///< 7 bits, NAME device class.
  int system_instance;           ///< 4 bits, NAME system instance.
  int industry_group;            ///< 3 bits, NAME industry group.
  int n2k_version;               ///< 16 bits, 2100 means version 2.100.
  int product_code;              ///< 16 bits, assigned by NMEA.
  std::string model_id;          ///< At most 32 printable ASCII characters.
  std::string software_version;  ///< At most 32 printable ASCII characters.
  std::string model_version;     ///< At most 32 printable ASCII characters.
  std::string serial_number;     ///< At most 32 printable ASCII characters.
  int certification_level;       ///< 8 bits.
  int load_equivalency;          ///< 8 bits, units of 50 mA.
};

/**
 * Resolve the identity announced on the NMEA 2000 bus.
 *
 * Each field is taken from the optional config section [Settings/NMEA2000]
 * when the key is present and valid, otherwise from the built-in default:
 *
 *   Key                 Default
 *   ManufacturerCode    2046
 *   DeviceInstance      0
 *   DeviceFunction      130 (display)
 *   DeviceClass         120 (display)
 *   SystemInstance      0
 *   IndustryGroup       4 (marine)
 *   NMEA2000Version     2100
 *   ProductCode         1772
 *   ModelID             OpenCPN
 *   SoftwareVersion     the OpenCPN version
 *   ModelVersion        the OpenCPN version
 *   SerialNumber        a number derived from the hostname
 *   CertificationLevel  0
 *   LoadEquivalency     0
 *
 * The unique number in the address claim is derived from SerialNumber when
 * that key is set, otherwise from the hostname. The section is read only,
 * OpenCPN never writes it.
 *
 * @param config Config object to read, or nullptr to get the defaults.
 * @param hostname Used to derive the default serial and unique number.
 */
N2kIdentity ResolveN2kIdentity(wxConfigBase* config,
                               const std::string& hostname);

/** Build the NAME sent in PGN 60928 (ISO Address Claim) for an identity. */
N2kName MakeN2kNodeName(const N2kIdentity& identity);

/** Build the payload of PGN 126996 (Product Information) for an identity. */
std::vector<uint8_t> MakeN2kProductInfoPayload(const N2kIdentity& identity);

/**
 * Optional network management data, read from the same config section
 * [Settings/NMEA2000]. Nothing here is sent unless its key is present.
 */
struct N2kNetworkConfig {
  /** Send PGN 126993 (Heartbeat) every 60 s. */
  bool heartbeat = false;

  /** Answer requests for PGN 126464 with the transmit PGN list. */
  bool has_tx_pgns = false;
  std::vector<uint32_t> tx_pgns;

  /** Answer requests for PGN 126464 with the receive PGN list. */
  bool has_rx_pgns = false;
  std::vector<uint32_t> rx_pgns;

  /** Answer requests for PGN 126998 (Configuration Information). */
  bool has_config_info = false;
  std::string installation_description1;  ///< At most 70 ASCII characters.
  std::string installation_description2;  ///< At most 70 ASCII characters.
  std::string manufacturer_information;   ///< At most 70 ASCII characters.
};

/**
 * Resolve the optional network management data.
 *
 *   Key                       Effect when present
 *   Heartbeat                 1: send PGN 126993 every 60 s
 *   TxPgns                    PGN 126464 transmit list, comma separated
 *   RxPgns                    PGN 126464 receive list, comma separated
 *   InstallationDescription1  Text in PGN 126998
 *   InstallationDescription2  Text in PGN 126998
 *   ManufacturerInformation   Text in PGN 126998
 *
 * A request for PGN 126998 is answered when at least one of its three keys
 * is present. Without these keys no new message is sent. The section is read
 * only, OpenCPN never writes it.
 *
 * @param config Config object to read, or nullptr to get the defaults.
 */
N2kNetworkConfig ResolveN2kNetworkConfig(wxConfigBase* config);

/**
 * Build the payload of PGN 126993 (Heartbeat).
 * @param interval_ms Interval between two heartbeats.
 * @param sequence Counter incremented for each heartbeat, 0..252.
 */
std::vector<uint8_t> MakeN2kHeartbeatPayload(unsigned interval_ms,
                                             uint8_t sequence);

/**
 * Build the payload of PGN 126464 (PGN List).
 * @param transmit True for the transmit list, false for the receive list.
 */
std::vector<uint8_t> MakeN2kPgnListPayload(bool transmit,
                                           const std::vector<uint32_t>& pgns);

/** Build the payload of PGN 126998 (Configuration Information). */
std::vector<uint8_t> MakeN2kConfigInfoPayload(const N2kNetworkConfig& config);

class CommDriverN2KSocketCAN : public CommDriverN2K,
                               public DriverStatsProvider {
public:
  static std::unique_ptr<CommDriverN2KSocketCAN> Create(
      const ConnectionParams* params, DriverListener& listener);

  virtual ~CommDriverN2KSocketCAN();

  void SetListener(DriverListener& l) override { m_listener = l; }

  bool SendMessage(std::shared_ptr<const NavMsg> msg,
                   std::shared_ptr<const NavAddr> addr) = 0;  // override;

  virtual bool Open() = 0;
  virtual void Close() = 0;

  void UpdateAttrCanAddress();
  DriverStats GetDriverStats() const override { return m_driver_stats; }
  void SetDriverStats(DriverStats _stats) { m_driver_stats = _stats; }

protected:
  CommDriverN2KSocketCAN(const ConnectionParams* params,
                         DriverListener& listener);
  ConnectionParams m_params;
  DriverListener& m_listener;
  StatsTimer m_stats_timer;

private:
  bool m_ok;
  std::string m_portstring;
  std::string m_baudrate;
  DriverStats m_driver_stats;
};

#endif  // guard
