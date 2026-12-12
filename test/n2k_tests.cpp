#ifndef __linux__
#error "This file can only be compiled on Linux."
#endif

#include <stdio.h>

#include <gtest/gtest.h>

#include <wx/app.h>

#include "config.h"

#include "model/ais_state_vars.h"
#include "model/cli_platform.h"
#include "model/cmdline.h"
#include "model/comm_ais.h"
#include "model/comm_appmsg_bus.h"
#include "model/comm_bridge.h"
#include "model/comm_drv_file.h"
#include "model/comm_drv_registry.h"
#include "model/comm_navmsg_bus.h"
#include "model/config_vars.h"
#include "model/conn_params.h"
#include "observable_confvar.h"
#include "model/ocpn_types.h"
#include "model/own_ship.h"
#include "model/routeman.h"
#include "model/ais_defs.h"
#include "model/ais_decoder.h"
#include "model/select.h"

#include "model/comm_drv_n2k_socketcan.h"

#include <wx/fileconf.h>
#include <wx/sstream.h>

#ifdef _MSC_VER
const static std::string kSEP("\\");
#else
const static std::string kSEP("/");
#endif
static const std::vector<std::pair<double, double>> expected_targets = {
    {56.7018, 8.2187},  {56.7047, 8.22219}, {56.7031, 8.22308},
    {56.6974, 8.2182},  {56.608, 8.13714},  {57.0929, 7.91285},
    {56.6969, 8.21844}, {56.702, 8.21929},  {56.7012, 8.22062},
    {56.6977, 8.2199},  {56.6982, 8.21946}, {56.7029, 8.22314},
    {56.701, 8.21929},  {56.7018, 8.2187},  {56.7047, 8.22219},
    {56.7031, 8.22308}, {56.6974, 8.2182},  {56.608, 8.13714},
    {57.0929, 7.91285}, {56.6969, 8.21844}, {56.702, 8.21929},
    {56.7012, 8.22062}, {56.6977, 8.2199},  {56.6982, 8.21946},
    {56.7029, 8.22314}, {56.701, 8.21929},  {56.7018, 8.2187},
    {56.7047, 8.22219}, {56.7031, 8.22308}, {56.6974, 8.2182},
    {56.608, 8.13714},  {57.0929, 7.91285}, {56.6969, 8.21844},
    {56.702, 8.21929},  {56.7012, 8.22062}, {56.6977, 8.2199},
    {56.6982, 8.21946}, {56.7029, 8.22314}, {56.701, 8.21929},
    {56.7018, 8.2187},  {56.7047, 8.22219}, {56.7031, 8.22308},
    {56.6974, 8.2182},  {56.608, 8.13714},  {57.0929, 7.91285},
    {56.6969, 8.21844}, {56.702, 8.21929},  {56.7012, 8.22062},
    {56.6977, 8.2199},  {56.6982, 8.21946}, {56.7029, 8.22314},
    {56.701, 8.21929}};

class AISTargetAlertDialog;
class Multiplexer;

extern Multiplexer* g_pMUX;
extern std::vector<Track*> g_TrackList;
extern wxString AISTargetNameFileName;

extern BasePlatform* g_BasePlatform;
extern void* g_pi_manager;

extern bool g_bHDT_Rx;
extern int g_NMEAAPBPrecision;

extern Select* pSelectAIS;
extern Select* pSelect;
extern AisDecoder* g_pAIS;

int int0 = -1;
int int1 = -1;
int int2 = -1;

using namespace std;

static void CheckAisTargets() {
  auto found_targets = pSelectAIS->GetSelectList();
  for (auto t : expected_targets) {
    bool found = false;
    for (auto it = found_targets->begin(); it != found_targets->end(); it++) {
      auto found_target = *it;
      if (std::abs(found_target->m_slat - t.first) < 0.0001 &&
          std::abs(found_target->m_slon - t.second) < 0.0001) {
        found = true;
        break;
      }
    }
    EXPECT_TRUE(found) << "Cannot find lat: " << t.first
                       << ", lon: " << t.second << "in target list";
  }
}

FILE* RunRecordedBuffer() {
  string path("..");
  path += kSEP + ".." + kSEP + "test" + kSEP + "testdata" + kSEP +
          "candump-2022-07-30_102821-head.log";
  string cmd("canplayer -I ");
  cmd += path + " vcan0=can0";
  FILE* f = popen(cmd.c_str(), "r");
  EXPECT_TRUE(f != 0);
  return f;
}

class N2kTest : public testing::Test {
public:
  N2kTest() : testing::Test(), app(0) {}

protected:
  wxAppConsole* app;

  virtual void SetUp() override {
    g_BasePlatform = new BasePlatform();
    pSelectAIS = new Select();
    pSelect = new Select();
    g_pAIS = new AisDecoder(AisDecoderCallbacks());

    char argv0[] = "n2k_test.exe";
    char* argv[1] = {argv0};
    int argc = 1;
    wxApp::SetInstance(app);
    wxEntryStart(argc, argv);

    app->OnInit();
  }

  virtual void TearDown() override { app->OnExit(); }
};

#ifdef __linux__  // linux-only socketcan driver setup

class N2kTestDriverRegistry : public wxAppConsole {
public:
  N2kTestDriverRegistry() : wxAppConsole() {};

  bool OnInit() {
    wxAppConsole::OnInit();

    auto& registry = CommDriverRegistry::GetInstance();
    int start_size = registry.GetDrivers().size();

    auto& msgbus = NavMsgBus::GetInstance();
    ConnectionParams params;
    params.socketCAN_port = "vcan0";
    params.Type = SOCKETCAN;
    auto driver = CommDriverN2KSocketCAN::Create(&params, msgbus);
    auto raw_driver = driver.get();
    CommDriverRegistry::GetInstance().Activate(std::move(driver));
    ProcessPendingEvents();
    int0 = registry.GetDrivers().size() - start_size;
    raw_driver->Close();
    int1 = registry.GetDrivers().size() - start_size;
    registry.CloseAllDrivers();
    int2 = registry.GetDrivers().size();
    return true;
  }
};

class N2kTestData : public wxAppConsole {
public:
  N2kTestData() : wxAppConsole() {}

  bool OnInit() {
    string path("..");
    path += kSEP + ".." + kSEP + "test" + kSEP + "testdata" + kSEP +
            "candump-2022-07-30_102821-head.log";
    string cmd("canplayer -I ");
    cmd += path + " vcan0=can0";
    FILE* f = popen(cmd.c_str(), "r");
    N2kTestData n2k_test_data;

    wxAppConsole::OnInit();
    auto& registry = CommDriverRegistry::GetInstance();
    auto& msgbus = NavMsgBus::GetInstance();
    ConnectionParams params;
    params.socketCAN_port = "vcan0";
    params.Type = SOCKETCAN;
    auto driver = CommDriverN2KSocketCAN::Create(&params, msgbus);
    auto& comm_bridge = CommBridge::GetInstance();
    CommDriverRegistry::GetInstance().Activate(std::move(driver));
    ProcessPendingEvents();

    int i = pclose(f);
    EXPECT_TRUE(i == 0) << "Error running the canplayer command\n";
    return true;
  }
};

class N2kRunLog : public wxAppConsole {
public:
  N2kRunLog() : wxAppConsole() {}

  bool OnInit() {
    wxAppConsole::OnInit();

    // Observable::Clear();
    g_BasePlatform = new BasePlatform();
    delete pSelectAIS;
    pSelectAIS = new Select();
    delete pSelect;
    pSelect = new Select();
    delete g_pAIS;
    g_pAIS = new AisDecoder(AisDecoderCallbacks());
    auto& msgbus = NavMsgBus::GetInstance();
    params.socketCAN_port = "vcan0";
    params.Type = SOCKETCAN;
    driver = CommDriverN2KSocketCAN::Create(&params, msgbus);
    CommBridge::GetInstance();
    CommDriverRegistry::GetInstance().Activate(std::move(driver));
    return true;
  }

  int OnRun() {
    FILE* f = RunRecordedBuffer();
    int i = pclose(f);
    EXPECT_TRUE(i == 0) << "Error running the canplayer command\n";
    ProcessPendingEvents();
    driver->Close();
    return 0;
  }

private:
  std::unique_ptr<CommDriverN2KSocketCAN> driver;
  ConnectionParams params;
};

#endif

class LogProcessing : public N2kTest {
public:
  LogProcessing() : N2kTest() { app = new N2kRunLog(); }
};

/** The hostname hash the driver used before identity was configurable. */
static uint32_t LegacyHostnameHash(const std::string& hostname) {
  int hash = 0;
  for (const char ch : hostname) hash = hash + (hash << 5) + ch + (ch << 7);
  return (hash ^ (hash >> 16)) & 0xffff;
}

/** Return the i'th 32 byte string field of a PGN 126996 payload. */
static std::string ProductInfoField(const std::vector<uint8_t>& payload,
                                    int i) {
  std::string field(payload.begin() + 4 + i * 32,
                    payload.begin() + 4 + (i + 1) * 32);
  return field.substr(0, field.find('\0'));
}

TEST(N2kIdentity, DefaultsWithoutConfig) {
  auto identity = ResolveN2kIdentity(nullptr, "nav-laptop");
  EXPECT_EQ(identity.manufacturer_code, 2046);
  EXPECT_EQ(identity.model_id, "OpenCPN");
  EXPECT_EQ(identity.software_version, PACKAGE_VERSION);
  EXPECT_EQ(identity.model_version, PACKAGE_VERSION);
  EXPECT_EQ(identity.unique_number, LegacyHostnameHash("nav-laptop"));
  EXPECT_EQ(identity.serial_number, std::to_string(identity.unique_number));
  EXPECT_EQ(identity.device_instance, 0);
  EXPECT_EQ(identity.device_function, 130);
  EXPECT_EQ(identity.device_class, 120);
  EXPECT_EQ(identity.system_instance, 0);
  EXPECT_EQ(identity.industry_group, 4);
  EXPECT_EQ(identity.n2k_version, 2100);
  EXPECT_EQ(identity.product_code, 1772);
  EXPECT_EQ(identity.certification_level, 0);
  EXPECT_EQ(identity.load_equivalency, 0);
}

TEST(N2kIdentity, DefaultsWithoutSection) {
  wxStringInputStream stream("[Settings]\nSomething=1\n");
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  auto defaults = ResolveN2kIdentity(nullptr, "nav-laptop");
  EXPECT_EQ(identity.manufacturer_code, defaults.manufacturer_code);
  EXPECT_EQ(identity.unique_number, defaults.unique_number);
  EXPECT_EQ(identity.model_id, defaults.model_id);
  EXPECT_EQ(identity.software_version, defaults.software_version);
  EXPECT_EQ(identity.model_version, defaults.model_version);
  EXPECT_EQ(identity.serial_number, defaults.serial_number);

  // Resolving must not add the section to a config which lacks it.
  EXPECT_FALSE(config.HasGroup("/Settings/NMEA2000"));
  EXPECT_EQ(config.GetPath(), "");
}

TEST(N2kIdentity, ConfigOverridesDefaults) {
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "ManufacturerCode=1714\n"
      "ModelID=Deeprey MFD\n"
      "SoftwareVersion=1.1.0\n"
      "ModelVersion=V1.0\n"
      "SerialNumber=MFD-26-000001-3\n");
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  EXPECT_EQ(identity.manufacturer_code, 1714);
  EXPECT_EQ(identity.model_id, "Deeprey MFD");
  EXPECT_EQ(identity.software_version, "1.1.0");
  EXPECT_EQ(identity.model_version, "V1.0");
  EXPECT_EQ(identity.serial_number, "MFD-26-000001-3");
  EXPECT_LE(identity.unique_number, 0x1fffffu);

  // The config path in use by the caller is left untouched.
  EXPECT_EQ(config.GetPath(), "");
}

TEST(N2kIdentity, UniqueNumberFollowsSerialNotHostname) {
  wxStringInputStream stream1(
      "[Settings/NMEA2000]\nSerialNumber=MFD-26-000001-3\n");
  wxStringInputStream stream2(
      "[Settings/NMEA2000]\nSerialNumber=MFD-26-000002-1\n");
  wxFileConfig config1(stream1);
  wxFileConfig config2(stream2);
  auto unit1 = ResolveN2kIdentity(&config1, "deeprey-linux-os");
  auto unit2 = ResolveN2kIdentity(&config2, "deeprey-linux-os");
  auto unit1_renamed = ResolveN2kIdentity(&config1, "other-host");
  EXPECT_NE(unit1.unique_number, unit2.unique_number);
  EXPECT_EQ(unit1.unique_number, unit1_renamed.unique_number);
}

TEST(N2kIdentity, PartialConfigFallsBackPerField) {
  wxStringInputStream stream("[Settings/NMEA2000]\nModelID=Deeprey MFD\n");
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  auto defaults = ResolveN2kIdentity(nullptr, "nav-laptop");
  EXPECT_EQ(identity.model_id, "Deeprey MFD");
  EXPECT_EQ(identity.manufacturer_code, defaults.manufacturer_code);
  EXPECT_EQ(identity.unique_number, defaults.unique_number);
  EXPECT_EQ(identity.software_version, defaults.software_version);
  EXPECT_EQ(identity.serial_number, defaults.serial_number);
}

TEST(N2kIdentity, InvalidValuesFallBack) {
  wxLogNull no_log;
  for (const char* code : {"2048", "-1", "abc", "17x4", ""}) {
    std::string text("[Settings/NMEA2000]\nManufacturerCode=");
    text += std::string(code) + "\nModelID=   \n";
    wxStringInputStream stream(text);
    wxFileConfig config(stream);
    auto identity = ResolveN2kIdentity(&config, "nav-laptop");
    EXPECT_EQ(identity.manufacturer_code, 2046) << "code: " << code;
    EXPECT_EQ(identity.model_id, "OpenCPN");
  }
}

TEST(N2kIdentity, StringsAreTruncatedAndAscii) {
  wxLogNull no_log;
  wxStringInputStream stream(
      wxString::FromUTF8("[Settings/NMEA2000]\n"
                         "ModelID=0123456789012345678901234567890123456789\n"
                         "ModelVersion=R\xc3\xa9v 2\n"));
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  EXPECT_EQ(identity.model_id, "01234567890123456789012345678901");
  for (const char ch : identity.model_version) {
    EXPECT_TRUE(ch >= 0x20 && ch <= 0x7e);
  }
  EXPECT_EQ(identity.model_version.front(), 'R');
  EXPECT_EQ(identity.model_version.back(), '2');
}

TEST(N2kIdentity, ProductInfoPayload) {
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "ModelID=Deeprey MFD\n"
      "SoftwareVersion=1.1.0\n"
      "ModelVersion=V1.0\n"
      "SerialNumber=MFD-26-000001-3\n");
  wxFileConfig config(stream);
  auto payload =
      MakeN2kProductInfoPayload(ResolveN2kIdentity(&config, "nav-laptop"));
  ASSERT_EQ(payload.size(), 134u);
  EXPECT_EQ(payload[0] | (payload[1] << 8), 2100);  // NMEA 2000 version
  EXPECT_EQ(payload[2] | (payload[3] << 8), 1772);  // Product code
  EXPECT_EQ(ProductInfoField(payload, 0), "Deeprey MFD");
  EXPECT_EQ(ProductInfoField(payload, 1), "1.1.0");
  EXPECT_EQ(ProductInfoField(payload, 2), "V1.0");
  EXPECT_EQ(ProductInfoField(payload, 3), "MFD-26-000001-3");
  EXPECT_EQ(payload[132], 0);  // Certification level
  EXPECT_EQ(payload[133], 0);  // Load equivalency

  // A field filling all 32 bytes must not spill into the next one.
  N2kIdentity full = ResolveN2kIdentity(nullptr, "nav-laptop");
  full.model_id = std::string(32, 'A');
  auto full_payload = MakeN2kProductInfoPayload(full);
  ASSERT_EQ(full_payload.size(), 134u);
  EXPECT_EQ(full_payload[35], 'A');
  EXPECT_EQ(ProductInfoField(full_payload, 1), PACKAGE_VERSION);
}

TEST(N2kIdentity, DefaultNodeName) {
  auto identity = ResolveN2kIdentity(nullptr, "nav-laptop");
  auto name = MakeN2kNodeName(identity);
  EXPECT_EQ(name.value.UnicNumberAndManCode,
            (2046u << 21) | identity.unique_number);
  EXPECT_EQ(name.value.DeviceInstance, 0);
  EXPECT_EQ(name.value.DeviceFunction, 130);
  EXPECT_EQ(name.value.DeviceClass, 120 << 1);
  // Arbitrary address capable, industry group 4, system instance 0.
  EXPECT_EQ(name.value.IndustryGroupAndSystemInstance, 0xC0);
}

TEST(N2kIdentity, ConfigOverridesNameFields) {
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "ManufacturerCode=1714\n"
      "SerialNumber=MFD-26-000001-3\n"
      "DeviceInstance=3\n"
      "DeviceFunction=140\n"
      "DeviceClass=25\n"
      "SystemInstance=2\n"
      "IndustryGroup=1\n");
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  EXPECT_EQ(identity.device_instance, 3);
  EXPECT_EQ(identity.device_function, 140);
  EXPECT_EQ(identity.device_class, 25);
  EXPECT_EQ(identity.system_instance, 2);
  EXPECT_EQ(identity.industry_group, 1);

  auto name = MakeN2kNodeName(identity);
  EXPECT_EQ(name.value.UnicNumberAndManCode,
            (1714u << 21) | identity.unique_number);
  EXPECT_EQ(name.value.DeviceInstance, 3);
  EXPECT_EQ(name.value.DeviceFunction, 140);
  EXPECT_EQ(name.value.DeviceClass, 25 << 1);
  EXPECT_EQ(name.value.IndustryGroupAndSystemInstance, 0x80 | (1 << 4) | 2);
}

TEST(N2kIdentity, ConfigOverridesProductInfoFields) {
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "NMEA2000Version=3000\n"
      "ProductCode=12345\n"
      "CertificationLevel=1\n"
      "LoadEquivalency=2\n");
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  EXPECT_EQ(identity.n2k_version, 3000);
  EXPECT_EQ(identity.product_code, 12345);
  EXPECT_EQ(identity.certification_level, 1);
  EXPECT_EQ(identity.load_equivalency, 2);

  auto payload = MakeN2kProductInfoPayload(identity);
  ASSERT_EQ(payload.size(), 134u);
  EXPECT_EQ(payload[0] | (payload[1] << 8), 3000);
  EXPECT_EQ(payload[2] | (payload[3] << 8), 12345);
  EXPECT_EQ(ProductInfoField(payload, 0), "OpenCPN");
  EXPECT_EQ(payload[132], 1);
  EXPECT_EQ(payload[133], 2);
}

TEST(N2kIdentity, OutOfRangeNumbersFallBack) {
  wxLogNull no_log;
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "DeviceInstance=256\n"
      "DeviceFunction=-1\n"
      "DeviceClass=128\n"
      "SystemInstance=16\n"
      "IndustryGroup=8\n"
      "NMEA2000Version=65536\n"
      "ProductCode=abc\n"
      "CertificationLevel=256\n"
      "LoadEquivalency=1.5\n");
  wxFileConfig config(stream);
  auto identity = ResolveN2kIdentity(&config, "nav-laptop");
  auto defaults = ResolveN2kIdentity(nullptr, "nav-laptop");
  EXPECT_EQ(identity.device_instance, defaults.device_instance);
  EXPECT_EQ(identity.device_function, defaults.device_function);
  EXPECT_EQ(identity.device_class, defaults.device_class);
  EXPECT_EQ(identity.system_instance, defaults.system_instance);
  EXPECT_EQ(identity.industry_group, defaults.industry_group);
  EXPECT_EQ(identity.n2k_version, defaults.n2k_version);
  EXPECT_EQ(identity.product_code, defaults.product_code);
  EXPECT_EQ(identity.certification_level, defaults.certification_level);
  EXPECT_EQ(identity.load_equivalency, defaults.load_equivalency);
  EXPECT_EQ(MakeN2kNodeName(identity).GetName(),
            MakeN2kNodeName(defaults).GetName());
}

TEST(N2kNetwork, NothingEnabledByDefault) {
  for (const char* text : {"", "[Settings]\nSomething=1\n",
                           "[Settings/NMEA2000]\nManufacturerCode=1714\n"}) {
    wxStringInputStream stream(text);
    wxFileConfig config(stream);
    auto network = ResolveN2kNetworkConfig(&config);
    EXPECT_FALSE(network.heartbeat) << text;
    EXPECT_FALSE(network.has_tx_pgns) << text;
    EXPECT_FALSE(network.has_rx_pgns) << text;
    EXPECT_FALSE(network.has_config_info) << text;
    EXPECT_EQ(config.GetPath(), "");
  }
  auto network = ResolveN2kNetworkConfig(nullptr);
  EXPECT_FALSE(network.heartbeat);
  EXPECT_FALSE(network.has_tx_pgns);
  EXPECT_FALSE(network.has_rx_pgns);
  EXPECT_FALSE(network.has_config_info);

  // Resolving must not add the section to a config which lacks it.
  wxStringInputStream stream("[Settings]\nSomething=1\n");
  wxFileConfig config(stream);
  ResolveN2kNetworkConfig(&config);
  EXPECT_FALSE(config.HasGroup("/Settings/NMEA2000"));
}

TEST(N2kNetwork, HeartbeatKey) {
  wxLogNull no_log;
  for (const char* value : {"1"}) {
    wxStringInputStream stream(std::string("[Settings/NMEA2000]\nHeartbeat=") +
                               value + "\n");
    wxFileConfig config(stream);
    EXPECT_TRUE(ResolveN2kNetworkConfig(&config).heartbeat) << value;
  }
  for (const char* value : {"0", "", "2", "yes"}) {
    wxStringInputStream stream(std::string("[Settings/NMEA2000]\nHeartbeat=") +
                               value + "\n");
    wxFileConfig config(stream);
    EXPECT_FALSE(ResolveN2kNetworkConfig(&config).heartbeat) << value;
  }
}

TEST(N2kNetwork, HeartbeatPayload) {
  auto payload = MakeN2kHeartbeatPayload(60000, 7);
  ASSERT_EQ(payload.size(), 8u);
  EXPECT_EQ(payload[0] | (payload[1] << 8), 60000);  // Interval, ms
  EXPECT_EQ(payload[2], 7);                          // Sequence counter
  for (size_t i = 3; i < payload.size(); i++) EXPECT_EQ(payload[i], 0xFF);
}

TEST(N2kNetwork, PgnLists) {
  wxLogNull no_log;
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "TxPgns=59392, 59904,60928;126996 126464,59904,abc,0,131072\n");
  wxFileConfig config(stream);
  auto network = ResolveN2kNetworkConfig(&config);
  EXPECT_TRUE(network.has_tx_pgns);
  EXPECT_EQ(network.tx_pgns,
            std::vector<uint32_t>({59392, 59904, 60928, 126996, 126464}));
  EXPECT_FALSE(network.has_rx_pgns);
  EXPECT_TRUE(network.rx_pgns.empty());

  // A key without value gives an empty list which is still answered.
  wxStringInputStream stream2("[Settings/NMEA2000]\nRxPgns=\n");
  wxFileConfig config2(stream2);
  auto network2 = ResolveN2kNetworkConfig(&config2);
  EXPECT_FALSE(network2.has_tx_pgns);
  EXPECT_TRUE(network2.has_rx_pgns);
  EXPECT_TRUE(network2.rx_pgns.empty());
}

TEST(N2kNetwork, PgnListIsLimitedToOneFastMessage) {
  wxLogNull no_log;
  std::string text("[Settings/NMEA2000]\nRxPgns=");
  for (int i = 0; i < 100; i++) text += std::to_string(127000 + i) + ",";
  wxStringInputStream stream(text + "\n");
  wxFileConfig config(stream);
  auto network = ResolveN2kNetworkConfig(&config);
  EXPECT_EQ(network.rx_pgns.size(), 74u);
  EXPECT_LE(MakeN2kPgnListPayload(false, network.rx_pgns).size(), 223u);
}

TEST(N2kNetwork, PgnListPayload) {
  auto tx = MakeN2kPgnListPayload(true, {59904, 126996});
  ASSERT_EQ(tx.size(), 7u);
  EXPECT_EQ(tx[0], 0);  // Transmit list
  EXPECT_EQ(tx[1] | (tx[2] << 8) | (tx[3] << 16), 59904);
  EXPECT_EQ(tx[4] | (tx[5] << 8) | (tx[6] << 16), 126996);

  auto rx = MakeN2kPgnListPayload(false, {});
  ASSERT_EQ(rx.size(), 1u);
  EXPECT_EQ(rx[0], 1);  // Receive list
}

TEST(N2kNetwork, ConfigInfo) {
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "InstallationDescription1=Helm\n"
      "ManufacturerInformation=Deeprey\n");
  wxFileConfig config(stream);
  auto network = ResolveN2kNetworkConfig(&config);
  EXPECT_TRUE(network.has_config_info);
  EXPECT_EQ(network.installation_description1, "Helm");
  EXPECT_EQ(network.installation_description2, "");
  EXPECT_EQ(network.manufacturer_information, "Deeprey");

  // Each text is sent as length, type (ASCII) and characters.
  auto payload = MakeN2kConfigInfoPayload(network);
  const std::vector<uint8_t> expected = {6, 1,   'H', 'e', 'l', 'm', 2,   1,  9,
                                         1, 'D', 'e', 'e', 'p', 'r', 'e', 'y'};
  EXPECT_EQ(payload, expected);
}

TEST(N2kNetwork, ConfigInfoFitsOneFastMessage) {
  wxLogNull no_log;
  const std::string long_text(100, 'x');
  wxStringInputStream stream(
      "[Settings/NMEA2000]\n"
      "InstallationDescription1=" +
      long_text +
      "\n"
      "InstallationDescription2=" +
      long_text +
      "\n"
      "ManufacturerInformation=" +
      long_text + "\n");
  wxFileConfig config(stream);
  auto network = ResolveN2kNetworkConfig(&config);
  EXPECT_EQ(network.installation_description1.size(), 70u);
  EXPECT_EQ(network.installation_description2.size(), 70u);
  EXPECT_EQ(network.manufacturer_information.size(), 70u);
  EXPECT_LE(MakeN2kConfigInfoPayload(network).size(), 223u);
}

#ifndef OCPN_DISTRO_BUILD
TEST(DriverRegistry, RegisterDriver) {
  N2kTestDriverRegistry app;
  app.OnInit();
  EXPECT_EQ(int0, 1);  // Driver activated and registered
  EXPECT_EQ(int1, 1);  // Driver closed.
  EXPECT_EQ(int2, 0);  // All drivers closed.
}
#endif

#ifdef ENABLE_VCAN_TESTS
TEST(CanEnvironment, vcan0) {
  char line[256];
  FILE* f = popen("ip address show vcan0", "r");
  char* r = fgets(line, sizeof(line), f);
  EXPECT_TRUE(r != 0) << "The vcan0 device is not available (?) \n";
  int i = pclose(f);
  EXPECT_TRUE(i == 0) << "Error running the ip(8) command\n";
}

TEST(CanEnvironment, canplayer) {
  gLat = 0;
  gLon = 0;
  string path("..");
  path += kSEP + ".." + kSEP + "test" + kSEP + "testdata" + kSEP +
          "candump-2022-07-30_102821-head.log";
  string cmd("canplayer -I ");
  cmd += path + " vcan0=can0";
  FILE* f = popen(cmd.c_str(), "r");
  int i = pclose(f);
  EXPECT_TRUE(i == 0) << "Error running the canplayer command\n";
}

TEST(DriverProcessing, base) {
  N2kTestDriverRegistry app;
  app.OnInit();
  EXPECT_EQ(int0, 1);
  EXPECT_EQ(int1, 0);
  EXPECT_EQ(int2, 0);
  std::cerr << "DriverProcessing, gSog: " << gSog << "\n";
  std::cerr << "LogProcessing, gCog: " << gCog << "\n";
  gCog = 0;
  gSog = 0;
}

TEST(LogProcessing, base) {
  N2kRunLog n2k_run_log;
  n2k_run_log.OnInit();
  n2k_run_log.OnRun();
  EXPECT_NEAR(gLat, 56.7064, 0.0001);
  EXPECT_NEAR(gLon, 8.22156, 0.0001);
  CheckAisTargets();
}
#endif  // ENABLE_VCAN_TESTS
