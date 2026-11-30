#include "config.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <thread>

#include <wx/app.h>
#include <wx/event.h>
#include <wx/evtloop.h>
#include <wx/fileconf.h>
#include <wx/jsonval.h>

#include <wx/timer.h>

#include <gtest/gtest.h>

#include "ocpn-nlohmann/json.hpp"
#include "observable/configvar.h"

#include "model/ais_bitstring.h"
#include "model/ais_decoder.h"
#include "model/ais_defs.h"
#include "model/ais_state_vars.h"
#include "model/cli_platform.h"
#include "model/comm_ais.h"
#include "model/comm_appmsg_bus.h"
#include "model/comm_bridge.h"
#include "model/comm_drv_factory.h"
#include "model/comm_drv_file.h"
#include "model/comm_drv_loopback.h"
#include "model/comm_drv_registry.h"
#include "model/comm_navmsg_bus.h"
#include "model/config_vars.h"
#include "model/datetime.h"
#include "model/ipc_api.h"
#include "model/logger.h"
#include "model/multiplexer.h"
#include "model/navutil_base.h"
#include "model/ocpn_types.h"
#include "model/ocpn_utils.h"
#include "model/own_ship.h"
#include "model/routeman.h"
#include "model/select.h"
#include "model/semantic_vers.h"
#include "model/std_instance_chk.h"
#include "ocpn_plugin.h"

#include "test_config.h"

// Macos up to 10.13
#if (defined(OCPN_GHC_FILESYSTEM) || \
     (defined(__clang_major__) && (__clang_major__ < 15)))
#include <ghc/filesystem.hpp>
namespace fs = ghc::filesystem;

// Ubuntu Bionic:
#elif !defined(__clang_major__) && defined(__GNUC__) && (__GNUC__ < 8)
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;

#else
#include <filesystem>
#include <utility>
namespace fs = std::filesystem;
#endif

using namespace std::literals::chrono_literals;

void* g_pi_manager = reinterpret_cast<void*>(1L);

wxLog* g_logger;

wxDEFINE_EVENT(EVT_FOO, ObservedEvt);
wxDEFINE_EVENT(EVT_BAR, ObservedEvt);

std::string s_result;
std::string s_result2;
std::string s_result3;

int int_result0;
bool bool_result0;

NavAddr::Bus s_bus;
AppMsg::Type s_apptype;

auto shared_navaddr_none = std::make_shared<NavAddr>();
auto shared_navaddr_none2000 = std::make_shared<NavAddr2000>();

wxLogStderr defaultLog;

#ifdef _MSC_VER
int setenv(const char* name, const char* value, bool overwrite) {
  if (!overwrite) {
    if (getenv(name)) return 1;
  }
  return _putenv_s(name, value);
}
#endif

static void ConfigSetup() {
  const auto config_orig = fs::path(TESTDATA) / "opencpn.conf";
  const auto config_path = fs::path(CMAKE_BINARY_DIR) / "opencpn.conf";
  std::remove(config_path.string().c_str());
  fs::copy(config_orig, config_path);
  InitBaseConfig(new wxFileConfig("", "", config_path.string()));
  g_BasePlatform = new BasePlatform();
  pSelectAIS = new Select();
  pSelect = new Select();
  g_pAIS = new AisDecoder(AisDecoderCallbacks());
}

class SillyDriver : public AbstractCommDriver {
public:
  SillyDriver() : AbstractCommDriver(NavAddr::Bus::TestBus, "silly") {}
  SillyDriver(const std::string& s)
      : AbstractCommDriver(NavAddr::Bus::TestBus, s) {}
  virtual ~SillyDriver() = default;

  virtual bool SendMessage(std::shared_ptr<const NavMsg> msg,
                           std::shared_ptr<const NavAddr> addr) {
    return false;
  }

  virtual void SetListener(DriverListener& listener) {}

  virtual void Activate() {};
};

class SillyListener : public DriverListener {
public:
  /** Handle a received message. */
  virtual void Notify(std::shared_ptr<const NavMsg> message) {
    s_result2 = NavAddr::BusToString(message->bus);

    auto base_ptr = message.get();
    auto n2k_msg = dynamic_cast<const Nmea2000Msg*>(base_ptr);
    s_result3 = n2k_msg->PGN.to_string();

    std::stringstream ss;
    std::for_each(n2k_msg->payload.begin(), n2k_msg->payload.end(),
                  [&ss](unsigned char c) { ss << static_cast<char>(c); });
    s_result = ss.str();
  }

  /** Handle driver status change. */
  virtual void Notify(const AbstractCommDriver& driver) {}
};

class BasicTest : public wxAppConsole {
public:
  BasicTest() {
    const auto config_orig = fs::path(TESTDATA) / "opencpn.conf";
    const auto config_path = fs::path(CMAKE_BINARY_DIR) / "opencpn.conf";
    auto logfile = fs::path(CMAKE_BINARY_DIR) / "unittests.log";
    wxLog::SetActiveTarget(new OcpnLog(logfile.string().c_str()));
    wxLog::SetLogLevel(wxLOG_Debug);
    wxLog::FlushActive();
    std::remove(config_path.string().c_str());
    fs::copy(config_orig, config_path);
    InitBaseConfig(new wxFileConfig("", "", config_path.string()));
    g_BasePlatform = new BasePlatform();
    pSelectAIS = new Select();
    pSelect = new Select();
    g_pAIS = new AisDecoder(AisDecoderCallbacks());

    Work();
  }
  virtual void Work() { std::this_thread::sleep_for(20ms); }
};

class MsgCliApp : public BasicTest {
public:
  class Sink : public wxEvtHandler {
  private:
    ObservableListener listener;

  public:
    Sink() {
      obs::Observable observable("1234");
      listener.Listen(observable, this, EVT_BAR);
      Bind(EVT_BAR, [&](ObservedEvt ev) {
        auto msg = ev.GetSharedPtr();
        auto n2000_msg = std::static_pointer_cast<const Nmea2000Msg>(msg);
        std::string s(n2000_msg->payload.begin(), n2000_msg->payload.end());
        s_result = s;
        s_bus = n2000_msg->bus;
      });
    }
  };

  class Source {
  public:
    Source() {
      std::string s("payload data");
      auto payload = std::vector<unsigned char>(s.begin(), s.end());
      auto id = static_cast<uint64_t>(1234);
      auto n2k_msg = std::make_shared<const Nmea2000Msg>(
          id, payload, shared_navaddr_none2000);
      obs::Observable observable("1234");
      observable.Notify(n2k_msg);
    }
  };

  MsgCliApp() : BasicTest() {}

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    // On loaded CPU:s, for example CI servers, the event might not make
    // it to the event queue before ProcessPendingEvents(). Observed on
    // at least launchpad. Correct fix would be to use a wxApp instead
    // and run it under xvfb or a Wayland composer in headless mode.
    do {
      Source source;
      std::this_thread::yield();
    } while (!HasPendingEvents());
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("payload data"));
    EXPECT_EQ(NavAddr::Bus::N2000, s_bus);
  }
};

class PluginMsgApp : public BasicTest {
public:
  class Source {
  public:
    Source() {
      auto msg = std::make_unique<PluginMsg>("foo", "bar");
      NavMsgBus::GetInstance().Notify(std::move(msg));
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = PluginMsg("foo", "");
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const PluginMsg>(ptr);
        s_result = plugin_msg->message;
        s_bus = plugin_msg->bus;
      });
    }
    ObservableListener listener;
  };

  PluginMsgApp() : BasicTest() {}

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("bar"));
    EXPECT_EQ(NavAddr::Bus::Plugin, s_bus);
  }
};

class PluginMsgApp2 : public BasicTest {
public:
  class Source {
  public:
    Source() {
      const auto& handles = GetActiveDrivers();
      auto found = std::find_if(
          handles.begin(), handles.end(), [](const DriverHandle& h) {
            return GetAttributes(h).at("protocol") == "internal";
          });
      EXPECT_TRUE(found != handles.end());
      static const std::string msg = "foo bar";
      auto payload =
          std::make_shared<std::vector<uint8_t>>(msg.begin(), msg.end());
      WriteCommDriver(*found, payload);
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = PluginMsg("foo", "");
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const PluginMsg>(ptr);
        s_result = plugin_msg->message;
        s_bus = plugin_msg->bus;
      });
    }
    ObservableListener listener;
  };

  PluginMsgApp2() : BasicTest() {}

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("bar"));
    EXPECT_EQ(NavAddr::Bus::Plugin, s_bus);
  }
};

class Loopback0183App : public BasicTest {
public:
  class Source {
  public:
    Source() {
      const auto& handles = GetActiveDrivers();
      auto found = std::find_if(
          handles.begin(), handles.end(), [](const DriverHandle& h) {
            return GetAttributes(h).at("protocol") == "loopback";
          });
      EXPECT_TRUE(found != handles.end());
      auto driver = *found;
      static const std::string msg =
          "nmea0183 TCP:signalk.stupan.se:10114 PMCAG $PMCAG,900,3-D,L*5B";
      auto payload =
          std::make_shared<std::vector<unsigned char>>(msg.begin(), msg.end());
      WriteCommDriver(driver, payload);
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = Nmea0183Msg("PMCAG");
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const Nmea0183Msg>(ptr);
        s_result = plugin_msg->payload;
        s_bus = plugin_msg->bus;
        s_result3 = plugin_msg->source->iface;
      });
    }
    ObservableListener listener;
  };

  Loopback0183App() : BasicTest() { Work(); }

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("$PMCAG,900,3-D,L*5B"));
    EXPECT_EQ(NavAddr::Bus::N0183, s_bus);
  }
};

class LoopbackBad2000App : public BasicTest {
public:
  class Source {
  public:
    Source() {
      const auto& handles = GetActiveDrivers();
      auto found = std::find_if(
          handles.begin(), handles.end(), [](const DriverHandle& h) {
            return GetAttributes(h).at("protocol") == "loopback";
          });
      EXPECT_TRUE(found != handles.end());
      auto driver = *found;
      static const std::string msg =
          "1760344254730,NMEA2000,COM5,130306,"
          "93 13 04 02 fd 01 ff 02 00 00 00 00 08 30 cf 01 fe 4a fa ff ff 0d ";
      auto payload =
          std::make_shared<std::vector<unsigned char>>(msg.begin(), msg.end());
      auto result = WriteCommDriver(driver, payload);
      EXPECT_EQ(result, RESULT_COMM_INVALID_PARMS);
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = Nmea2000Msg(129026);
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        using namespace std;
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const Nmea2000Msg>(ptr);
        std::stringstream ss;
        for (auto byte : plugin_msg->payload) {
          char buff[4];
          snprintf(buff, sizeof(buff), "%02x ", byte);
          ss << buff;
        }
        s_result = ss.str();
        s_bus = plugin_msg->bus;
        s_result2 = plugin_msg->PGN.to_string();
        s_result3 = plugin_msg->source->iface;
      });
    }
    ObservableListener listener;
  };

  LoopbackBad2000App() : BasicTest() { Work(); }

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();

    EXPECT_EQ(s_result, "");
    EXPECT_EQ(NavAddr::Bus::Undef, s_bus);
  }
};

class Loopback2000App : public BasicTest {
public:
  class Source {
  public:
    Source() {
      const auto& handles = GetActiveDrivers();
      auto found = std::find_if(
          handles.begin(), handles.end(), [](const DriverHandle& h) {
            return GetAttributes(h).at("protocol") == "loopback";
          });
      EXPECT_TRUE(found != handles.end());
      auto driver = *found;
      static const std::string msg =
          "NMEA2000 TCP:signalk.stupan.se:1455 129026 "
          "93 13 02 02 f8 01 ff 7f ff ff ff ff 08 00 fc ff ff 00 00 ff ff 55";
      auto payload =
          std::make_shared<std::vector<unsigned char>>(msg.begin(), msg.end());
      WriteCommDriver(driver, payload);
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = Nmea2000Msg(129026);
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        using namespace std;
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const Nmea2000Msg>(ptr);
        std::stringstream ss;
        for (auto byte : plugin_msg->payload) {
          char buff[4];
          snprintf(buff, sizeof(buff), "%02x ", byte);
          ss << buff;
        }
        s_result = ss.str();
        s_bus = plugin_msg->bus;
        s_result2 = plugin_msg->PGN.to_string();
        s_result3 = plugin_msg->source->iface;
      });
    }
    ObservableListener listener;
  };

  Loopback2000App() : BasicTest() { Work(); }

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();

    EXPECT_EQ(s_result, std::string("93 13 02 02 f8 01 ff 7f ff ff ff ff 08 00 "
                                    "fc ff ff 00 00 ff ff 55 "));
    EXPECT_EQ(NavAddr::Bus::N2000, s_bus);
  }
};

static const std::string kSignalkPayload =
    "SignalK signalk.stupan.se:3000 vessels.urn:mrn:imo:mmsi:265599691 "
    "{\"updates\":"
    "[{\"source\":{\"sentence\":\"VHW\",\"talker\":\"VD\",\"type\":"
    "\"NMEA0183\","
    "\"label\":\"VDR_halso\"},\"timestamp\":\"2025-08-16T17:50:38.136Z\","
    "\"values\":[{\"path\":\"navigation.headingMagnetic\",\"value\":3."
    "671090642898051},"
    "{\"path\":\"navigation.speedThroughWater\",\"value\":5.144445747704034}],"
    "\"$source\":\"VDR_halso.VD\"}],\"context\":\"vessels.urn:mrn:imo:mmsi:"
    "265599691\"}";

class LoopbackSignalkApp : public BasicTest {
public:
  class Source {
  public:
    Source() {
      const auto& handles = GetActiveDrivers();
      auto found = std::find_if(
          handles.begin(), handles.end(), [](const DriverHandle& h) {
            return GetAttributes(h).at("protocol") == "loopback";
          });
      EXPECT_TRUE(found != handles.end());
      auto driver = *found;
      static const std::string msg = kSignalkPayload;
      auto payload =
          std::make_shared<std::vector<unsigned char>>(msg.begin(), msg.end());
      WriteCommDriver(driver, payload);
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = SignalkMsg();
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        using namespace std;
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const SignalkMsg>(ptr);
        s_bus = plugin_msg->bus;

        s_result = plugin_msg->context_self;
        s_result2 = plugin_msg->raw_message;
        s_result3 = plugin_msg->source->iface;
      });
    }
    ObservableListener listener;
  };

  LoopbackSignalkApp() : BasicTest() { Work(); }

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();

    EXPECT_TRUE(s_result == "vessels.urn:mrn:imo:mmsi:265599691");
    EXPECT_EQ(NavAddr::Bus::Signalk, s_bus);
  }
};

class TransportCliApp : public BasicTest {
public:
  class Source {
  public:
    Source() {
      std::string s("payload data");
      auto payload = std::vector<unsigned char>(s.begin(), s.end());
      auto id = static_cast<uint64_t>(1234);
      auto msg =
          std::make_unique<Nmea2000Msg>(id, payload, shared_navaddr_none2000);
      NavMsgBus::GetInstance().Notify(std::move(msg));
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      Nmea2000Msg n2k_msg(static_cast<uint64_t>(1234));
      listener.Listen(n2k_msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto ptr = ev.GetSharedPtr();
        auto n2k_msg = std::static_pointer_cast<const Nmea2000Msg>(ptr);
        std::string s(n2k_msg->payload.begin(), n2k_msg->payload.end());
        s_result = s;
        s_bus = n2k_msg->bus;
      });
    }
    ObservableListener listener;
  };

  TransportCliApp() : BasicTest() {}

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("payload data"));
    EXPECT_EQ(NavAddr::Bus::N2000, s_bus);
  }
};

class All0183App : public BasicTest {
public:
  class Source {
  public:
    Source() {
      std::string payload("payload data");
      std::string id("GPGGA");
      auto msg1 =
          std::make_shared<Nmea0183Msg>(id, payload, shared_navaddr_none);
      auto msg_all = std::make_shared<const Nmea0183Msg>(*msg1, "ALL");
      NavMsgBus::GetInstance().Notify(std::move(msg_all));
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      listener.Listen(Nmea0183Msg::MessageKey("ALL"), this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto ptr = ev.GetSharedPtr();
        auto msg = std::static_pointer_cast<const Nmea0183Msg>(ptr);
        s_result = msg->payload;
        s_bus = msg->bus;
      });
    }
    ObservableListener listener;
  };

  All0183App() : BasicTest() {}

  void Work() {
    s_bus = NavAddr::Bus::Undef;
    s_result = "";
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("payload data"));
    EXPECT_EQ(NavAddr::Bus::N0183, s_bus);
  }
};

class ListenerCliApp : public BasicTest {
public:
  class Source {
  public:
    Source() {
      std::string s("payload data");
      auto payload = std::vector<unsigned char>(s.begin(), s.end());
      auto id = static_cast<uint64_t>(1234);
      auto msg =
          std::make_unique<Nmea2000Msg>(id, payload, shared_navaddr_none2000);
      NavMsgBus::GetInstance().Notify(std::move(msg));
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      ObservableListener listener;
      Nmea2000Msg n2k_msg(static_cast<uint64_t>(1234));
      listener.Listen(n2k_msg, this, EVT_FOO);
      listeners.push_back(std::move(listener));
      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto n2k_msg = obs::UnpackEvtPointer<Nmea2000Msg>(ev);
        std::string s(n2k_msg->payload.begin(), n2k_msg->payload.end());
        s_result = s;
        s_bus = n2k_msg->bus;
      });
    }
    std::vector<ObservableListener> listeners;
  };

  ListenerCliApp() : BasicTest() {}

  void Work() {
    s_bus = NavAddr::Bus::Undef;
    s_result = "";
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("payload data"));
    EXPECT_EQ(NavAddr::Bus::N2000, s_bus);
  }
};

class AppmsgCliApp : public BasicTest {
public:
  class Source {
  public:
    Source() {
      Position pos(65.2211, 21.4433, Position::Type::NE);
      auto fix = std::make_shared<GnssFix>(pos, 1659345030);
      AppMsgBus::GetInstance().Notify(std::move(fix));
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      listener.Listen(AppMsg(AppMsg::Type::GnssFix), this, EVT_FOO);
      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto msg = obs::UnpackEvtPointer<const AppMsg>(ev);
        auto fix = std::static_pointer_cast<const GnssFix>(msg);
        if (fix == 0) {
          std::cerr << "Cannot cast pointer\n" << std::flush;
        } else {
          s_result = fix->pos.to_string();
          s_apptype = fix->type;
        }
      });
    }

    ObservableListener listener;
  };

  AppmsgCliApp() : BasicTest() {}
  void Work() {
    s_apptype = AppMsg::Type::Undef;
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();
    EXPECT_EQ(s_result, std::string("65°22,11N 21°44,33E"));
    EXPECT_EQ(s_apptype, AppMsg::Type::GnssFix);
  };
};

class NavMsgApp : public BasicTest {
public:
  class Source {
  public:
    Source() {
      auto msg = std::make_unique<PluginMsg>("foo", "bar");
      NavMsgBus::GetInstance().Notify(std::move(msg));
      msg = std::make_unique<PluginMsg>("foo2", "bar2");
      NavMsgBus::GetInstance().Notify(std::move(msg));
    }
  };

  class Sink : public wxEvtHandler {
  public:
    Sink() {
      auto& t = NavMsgBus::GetInstance();
      auto msg = PluginMsg("foo", "");
      listener.Listen(msg, this, EVT_FOO);

      Bind(EVT_FOO, [&](ObservedEvt ev) {
        auto ptr = ev.GetSharedPtr();
        auto plugin_msg = std::static_pointer_cast<const PluginMsg>(ptr);
      });
    }
    ObservableListener listener;
  };

  NavMsgApp() : BasicTest() {}

  void Work() {
    s_result = "";
    s_bus = NavAddr::Bus::Undef;
    Sink sink;
    Source source;
    ProcessPendingEvents();
    auto& bus = NavMsgBus::GetInstance();
    EXPECT_TRUE(bus.GetActiveMessages().size() == 2);
    auto& msg_set = bus.GetActiveMessages();
    EXPECT_TRUE(msg_set.find("internal::foo") != msg_set.end());
    EXPECT_TRUE(msg_set.find("internal::foo2") != msg_set.end());
    EXPECT_TRUE(msg_set.find("internal::foo3") == msg_set.end());
  }
};

using namespace std;

#ifdef _MSC_VER
const static std::string kSEP("\\");
#else
const static std::string kSEP("/");
#endif

class GuernseyApp : public BasicTest {
public:
  GuernseyApp() : BasicTest() {}

  void Work() {
    vector<string> log;
    string path(TESTDATA);
    path += kSEP + "Guernesey-1659560590623.input.txt";
    auto& msgbus = NavMsgBus::GetInstance();
    auto driver = make_unique<FileCommDriver>("test-output.txt", path, msgbus);
    listener.Listen(Nmea0183Msg("GPGLL"), this, EVT_FOO);
    Bind(EVT_FOO, [&log](ObservedEvt ev) {
      auto ptr = ev.GetSharedPtr();
      auto n0183_msg = static_pointer_cast<const Nmea0183Msg>(ptr);
      log.push_back(n0183_msg->to_string());
    });
    CommDriverRegistry::GetInstance().Activate(std::move(driver));
    ProcessPendingEvents();
    EXPECT_EQ(log.size(), 14522);
  }

  ObservableListener listener;
};

class FindDriverApp : public BasicTest {
public:
  FindDriverApp() : BasicTest() {}

  void Work() override {
    std::vector<DriverPtr> drivers;
    std::vector<std::string> ifaces{"foo", "bar", "foobar"};
    for (const auto& iface : ifaces) {
      drivers.push_back(std::make_unique<SillyDriver>(SillyDriver(iface)));
    }
    auto& found1 = FindDriver(drivers, "bar");
    EXPECT_EQ(found1->iface, std::string("bar"));
    auto& found2 = FindDriver(drivers, "baz");
    EXPECT_FALSE(found2);
    auto file_drv = dynamic_cast<const FileCommDriver*>(found1.get());
    EXPECT_EQ(found1, nullptr);
  }
};

class PositionApp : public BasicTest {
public:
  void Work() override {
    Position p = Position::ParseGGA("5800.602,N,01145.789,E");
    EXPECT_NEAR(p.lat, 58.010033, 0.0001);
    EXPECT_NEAR(p.lon, 11.763150, 0.0001);
  }
};

class PriorityApp : public wxAppConsole {
public:
  PriorityApp(string inputfile) : wxAppConsole() {
    ConfigSetup();
    gLat = 0.0;
    gLon = 0.0;
    auto& msgbus = NavMsgBus::GetInstance();
    std::string path(TESTDATA);
    path += kSEP + inputfile;
    auto& comm_bridge = CommBridge::GetInstance();
    auto driver = make_unique<FileCommDriver>(inputfile + ".log", path, msgbus);
    CommDriverRegistry::GetInstance().Activate(std::move(driver));
    ProcessPendingEvents();
    EXPECT_NEAR(gLat, 57.6460, 0.004);
    EXPECT_NEAR(gLon, 11.7130, 0.004);
  }
};

class RegistryPersistApp : public BasicTest {
public:
  RegistryPersistApp() : BasicTest() {}

  void Work() {
    wxLog::SetActiveTarget(&defaultLog);
    int start_size = 0;
    if (true) {  // a scope
      auto driver = std::make_unique<SillyDriver>();
      auto& registry = CommDriverRegistry::GetInstance();
      start_size = registry.GetDrivers().size();
      registry.Activate(std::move(driver));
    }
    auto& registry = CommDriverRegistry::GetInstance();
    auto& drivers = registry.GetDrivers();
    EXPECT_EQ(registry.GetDrivers().size(), start_size + 1);
    EXPECT_EQ(registry.GetDrivers()[start_size]->iface, std::string("silly"));
    EXPECT_EQ(registry.GetDrivers()[start_size]->bus, NavAddr::Bus::TestBus);
  }
};

class PriorityApp2 : public BasicTest {
public:
  PriorityApp2() : BasicTest() {}
  void Work() override {
    const char* const GPGGA_1 =
        "$GPGGA,092212,5759.097,N,01144.345,E,1,06,1.9,3.5,M,39.4,M,,*4C";
    const char* const GPGGA_2 =
        "$GPGGA,092212,5755.043,N,01344.585,E,1,06,1.9,3.5,M,39.4,M,,*4C";
    auto& msgbus = NavMsgBus::GetInstance();
    auto& comm_bridge = CommBridge::GetInstance();

    auto addr1 = std::make_shared<NavAddr>(NavAddr0183("interface1"));
    auto m1 = std::make_shared<const Nmea0183Msg>(
        Nmea0183Msg("GPGGA", GPGGA_1, addr1));
    auto addr2 = std::make_shared<NavAddr>(NavAddr0183("interface2"));
    auto m2 = std::make_shared<const Nmea0183Msg>(
        Nmea0183Msg("GPGGA", GPGGA_2, addr2));
    msgbus.Notify(m1);
    msgbus.Notify(m2);
    ProcessPendingEvents();
    Position p = Position::ParseGGA("5759.097,N,01144.345,E");
    EXPECT_NEAR(gLat, p.lat, 0.0001);
    EXPECT_NEAR(gLon, p.lon, 0.0001);
  }
};

class AisVdoApp : public BasicTest {
public:
  AisVdoApp() : BasicTest() {
    gLat = 0.0;
    gLon = 0.0;
    const char* AISVDO_1 = "!AIVDO,1,1,,,B3uBrjP0;h=Koh`Bp1tEowrUsP06,0*31";
    int MMSI = 123456;
    auto& msgbus = NavMsgBus::GetInstance();
    auto& comm_bridge = CommBridge::GetInstance();

    auto addr1 = std::make_shared<NavAddr>(NavAddr0183("interface1"));
    auto m = std::make_shared<const Nmea0183Msg>(
        Nmea0183Msg("AIVDO", AISVDO_1, addr1));
    msgbus.Notify(m);
    ProcessPendingEvents();
    CallAfter([] {
      EXPECT_NEAR(gLat, 57.985758, 0.0001);
      EXPECT_NEAR(gLon, 11.740108, 0.0001);
    });
  }
};

// GetSignalkPayload() introduced in 1.19
#if API_VERSION_MINOR > 18
class SignalKApp : public BasicTest {
public:
  SignalKApp() : BasicTest() {}
  void Work() override {
    const char* const kJsonMsg = R"""(
    {
        "foo": 1,
        "bar": "bar value",
        "list" : [1, 2, 3]
    }
    )""";

    SignalkMsg signalk_msg("ownship_ctx", "global_ctx", kJsonMsg, "test_iface");

    const wxEventTypeTag<ObservedEvt> EvtTest(wxNewEventType());
    ObservedEvt ev(EvtTest);
    ev.SetSharedPtr(std::make_shared<SignalkMsg>(signalk_msg));

    auto payload = GetSignalkPayload(ev);
    const auto msg = *std::static_pointer_cast<const wxJSONValue>(payload);
    EXPECT_EQ(0, msg.ItemAt("ErrorCount").AsInt());
    EXPECT_EQ(0, msg.ItemAt("WarningCount").AsInt());
    EXPECT_EQ(wxString("ownship_ctx"), msg.ItemAt("ContextSelf").AsString());
    EXPECT_EQ(wxString("global_ctx"), msg.ItemAt("Context").AsString());
    EXPECT_EQ(1, msg.ItemAt("Data").ItemAt("foo").AsInt());
    EXPECT_EQ(wxString("bar value"),
              msg.ItemAt("Data").ItemAt("bar").AsString());
    EXPECT_EQ(1, msg.ItemAt("Data").ItemAt("list").ItemAt(0).AsInt());
  }
};
#endif

class AisDecodeApp : public BasicTest {
public:
  AisDecodeApp() : BasicTest() {}
  void Work() override {
    const char* AISVDO_1 = "!AIVDO,1,1,,,B3uBrjP0;h=Koh`Bp1tEowrUsP06,0*31";
    GenericPosDatEx gpd;
    AisError status = DecodeSingleVDO(AISVDO_1, &gpd);
    EXPECT_EQ(status, AIS_NoError);
  }
};

class AisVdmApp : public BasicTest {
public:
  AisVdmApp() : BasicTest() {
    const char* AISVDM_1 = "!AIVDM,1,1,,A,1535SB002qOg@MVLTi@b;H8V08;?,0*47";
    int MMSI = 338781000;
    auto& msgbus = NavMsgBus::GetInstance();
    auto& comm_bridge = CommBridge::GetInstance();

    auto addr1 = std::make_shared<NavAddr>(NavAddr0183("interface1"));
    auto m = std::make_shared<const Nmea0183Msg>(
        Nmea0183Msg("AIVDM", AISVDM_1, addr1));
    msgbus.Notify(m);
    ProcessPendingEvents();

    auto found = g_pAIS->GetTargetList().find(MMSI);
    EXPECT_NE(found, g_pAIS->GetTargetList().end());
    if (found != g_pAIS->GetTargetList().end()) {
      EXPECT_NEAR(found->second->Lat, 49.93760, 0.0001);
      EXPECT_NEAR(found->second->Lon, -3.65751, 0.0001);
    }
  }
};

class ObsTorture : public wxAppConsole {
public:
  class ObsListener : public wxEvtHandler {
  public:
    ObsListener() : wxEvtHandler() {
      wxDEFINE_EVENT(EVT_OBS_NOTIFY, ObservedEvt);
      m_listener.Listen("key1", this, EVT_OBS_NOTIFY);
      Bind(EVT_OBS_NOTIFY, [&](ObservedEvt& o) { OnNotify(o); });
    }

  private:
    void OnNotify(ObservedEvt& o) {
      auto s = obs::UnpackEvtPointer<std::string>(o);
      EXPECT_TRUE(*s == "arg1");
      int_result0++;
    }

    ObservableListener m_listener;
  };

  ObsTorture() {
    ObsListener l1;
    obs::Observable o("key1");
    std::vector<std::thread> threads;
    for (int i = 0; i < 10; i += 1) {
      threads.push_back(std::thread([&] {
        auto p = std::make_shared<const std::string>("arg1");
        o.Notify(p);
      }));
    }
    for (auto& t : threads) t.join();
    ProcessPendingEvents();
  }
};

#ifdef HAVE_UNISTD_H

class StdInstanceTest : public BasicTest {
public:
  StdInstanceTest() : BasicTest() {}

  void Work() override {
    auto cmd = std::string(CMAKE_BINARY_DIR) + "/test/std-instance";
    auto stream = popen(cmd.c_str(), "w");
    std::this_thread::sleep_for(200ms);
    StdInstanceCheck check1;
    EXPECT_TRUE(check1.IsMainInstance());
    fputs("foobar\n", stream);
    pclose(stream);
    std::this_thread::sleep_for(200ms);
    StdInstanceCheck check2;
    EXPECT_FALSE(check2.IsMainInstance());
  }
};
#endif

static void UpdateBool0() { bool_result0 = true; };

#ifdef __unix__
class StdInstanceCheck2 : public wxAppConsole {
public:
  StdInstanceCheck2() {
    SetAppName("opencpn_unittests");
    auto cmd = std::string(CMAKE_BINARY_DIR) + "/test/std-instance";
    auto stream = popen(cmd.c_str(), "w");
    std::this_thread::sleep_for(200ms);
    StdInstanceCheck check1;
    EXPECT_FALSE(check1.IsMainInstance());
    fputs("foobar\n", stream);
    pclose(stream);
    std::this_thread::sleep_for(200ms);
    StdInstanceCheck check2;
    EXPECT_TRUE(check2.IsMainInstance());
  }
};

#endif

#ifdef __unix__
class IpcClientTest : public BasicTest {
public:
  IpcClientTest() : BasicTest() {
    std::string server_cmd(CMAKE_BINARY_DIR);
    server_cmd += "/test/cli-server";
    stream = popen(server_cmd.c_str(), "r");
    EXPECT_TRUE(stream != NULL) << strerror(errno);
    std::this_thread::sleep_for(25ms);  // Need some time to start server
    char buff[1024];
    char* line = fgets(buff, sizeof(buff), stream);  // initial line, throw.
    EXPECT_TRUE(line);
  }
  static std::string GetSocketPath() {
    wxFileName path;
    try {
      if (getenv("OCPN_TEST_HOMEDIR"))
        path = wxFileName(getenv("OCPN_TEST_HOMEDIR"), "opencpn-ipc");
      else
        path = wxFileName("~/.opencpn", "opencpn-ipc");
      path.Normalize(wxPATH_NORM_TILDE);
      auto dirpath = path.GetPath();
      if (!wxFileName::DirExists(dirpath)) wxFileName::Mkdir(dirpath);
      return path.GetFullPath().ToStdString();
    } catch (std::exception& e) {
      std::string what = e.what();
      what += ", using path: " + path.GetFullPath().ToStdString();
      throw std::runtime_error(what);
    }
  }

protected:
  FILE* stream;
};

class CliRaise : public IpcClientTest {
public:
  CliRaise() : IpcClientTest() {
    IpcClient client(IpcClientTest::GetSocketPath());
    auto result = client.SendRaise();
    char buff[1024];
    char* line = fgets(buff, sizeof(buff), stream);
    EXPECT_TRUE(line);
    EXPECT_EQ(ocpn::trim(std::string(line)), "raise");

    EXPECT_TRUE(result.first);
    EXPECT_EQ(result.second.size(), 0);
    EXPECT_EQ(pclose(stream), 0);
  }
};

class IpcGetEndpoint : public IpcClientTest {
public:
  IpcGetEndpoint() {
    IpcClient client(IpcClientTest::GetSocketPath());
    auto result = client.GetRestEndpoint();

    EXPECT_TRUE(result.first);
    EXPECT_EQ(result.second, "0.0.0.0/api");
    EXPECT_EQ(pclose(stream), 0);
  }
};

class IpcOpen : public IpcClientTest {
public:
  IpcOpen() {
    IpcClient client(IpcClientTest::GetSocketPath());
    auto result = client.SendOpen("/foo/bar");

    EXPECT_TRUE(result.first);
    EXPECT_EQ(result.second, "/foo/bar");
    EXPECT_EQ(pclose(stream), 0);
  }
};
#endif  // __unix__

TEST(MsgFixture, ObservableMsg) { MsgCliApp app; };

TEST(Messaging, NavMsg) { TransportCliApp app; };

TEST(Messaging, All0183) { All0183App app; };

#ifndef _MSC_VER
// FIXME (leamas) Fails on string representation of UTF degrees 0x00B0 on Win
TEST(Messaging, AppMsg) { AppmsgCliApp app; };
#endif

// static void p1() { ObsListener l1; l1.Start(); }

TEST(Observable, torture) {
  int_result0 = 0;
  ObsTorture ot;
  EXPECT_EQ(int_result0, 10);
}

TEST(Drivers, Registry) {
  wxLog::SetActiveTarget(&defaultLog);
  DriverPtr driver1 = std::make_unique<SillyDriver>();
  auto& registry = CommDriverRegistry::GetInstance();
  registry.CloseAllDrivers();
  EXPECT_EQ(registry.GetDrivers().size(), 0);
  registry.Activate(std::move(driver1));
  auto& drivers = registry.GetDrivers();
  EXPECT_EQ(registry.GetDrivers().size(), 1);
  EXPECT_EQ(registry.GetDrivers()[0]->iface, string("silly"));
  EXPECT_EQ(registry.GetDrivers()[0]->bus, NavAddr::Bus::TestBus);

  /* Add it again, should be ignored. */
  DriverPtr driver2 = std::make_unique<SillyDriver>();
  auto iface = driver2->iface;
  auto bus = driver2->bus;
  registry.Activate(std::move(driver2));
  EXPECT_EQ(registry.GetDrivers().size(), 1);

  /* Add another one, should be accepted */
  DriverPtr driver3 = std::make_unique<SillyDriver>("orvar");

  registry.Activate(std::move(driver3));
  EXPECT_EQ(registry.GetDrivers().size(), 2);

  /* Remove one, leaving one in place. */
  auto& registered_driver = FindDriver(drivers, iface, bus);
  registry.Deactivate(registered_driver);
  EXPECT_EQ(registry.GetDrivers().size(), 1);
}

TEST(Navmsg2000, to_string) {
  wxLog::SetActiveTarget(&defaultLog);
  std::string s("payload data");
  auto payload = std::vector<unsigned char>(s.begin(), s.end());
  auto id = static_cast<uint64_t>(1234);
  auto msg =
      std::make_shared<Nmea2000Msg>(id, payload, shared_navaddr_none2000);
  EXPECT_EQ(string("n2000  pgn: 6385516 [  ]"), msg->to_string());
}

TEST(FileDriver, Registration) {
  wxLog::SetActiveTarget(&defaultLog);
  auto driver = std::make_unique<FileCommDriver>("test-output.txt");
  auto& registry = CommDriverRegistry::GetInstance();
  int start_size = registry.GetDrivers().size();
  registry.Activate(std::move(driver));
  auto& drivers = registry.GetDrivers();
  EXPECT_EQ(registry.GetDrivers().size(), start_size + 1);
}

TEST(FileDriver, output) {
  wxLog::SetActiveTarget(&defaultLog);
  auto driver = std::make_shared<FileCommDriver>("test-output.txt");
  std::string s("payload data");
  auto payload = std::vector<unsigned char>(s.begin(), s.end());
  auto id = static_cast<uint64_t>(1234);
  Nmea2000Msg msg(id, payload, shared_navaddr_none2000);
  remove("test-output.txt");

  driver->SendMessage(std::make_shared<const Nmea2000Msg>(msg),
                      std::make_shared<const NavAddr>());
  std::ifstream f("test-output.txt");
  stringstream ss;
  ss << f.rdbuf();
  EXPECT_EQ(ss.str(), string("n2000  pgn: 6385516 [  ]"));
}

TEST(Listeners, vector) { ListenerCliApp app; };

TEST(Guernsey, play_log) { GuernseyApp app; }

TEST(FindDriver, lookup) { FindDriverApp app; }

TEST(Registry, persistence) { RegistryPersistApp app; }

TEST(Position, ParseGGA) { PositionApp app; };

TEST(Priority, Framework) { PriorityApp app("stupan.se-10112-tcp.log.input"); }

TEST(Priority, DifferentSource) { PriorityApp2 app; }

TEST(AIS, Decoding) { AisDecodeApp app; }

TEST(AIS, AISVDO) { AisVdoApp app; }

TEST(AIS, AISVDM) { AisVdmApp app; }

class AisBitstringApp : public BasicTest {
public:
  AisBitstringApp() : BasicTest() { Work(); }
  void Work() override {
    // Bits beyond the payload are defined (zero), not whatever the stack held.
    AisBitstring one("1");
    EXPECT_EQ(one.GetBitCount(), 6);
    EXPECT_EQ(one.GetInt(1, 6), 1);
    EXPECT_EQ(one.GetInt(9, 30), 0);
    char name[21];
    EXPECT_EQ(one.GetStr(7, 120, name, 20), 20);
    EXPECT_EQ(std::string(name), std::string(20, '@'));

    // Payloads longer than AIS_MAX_MESSAGE_LEN are truncated, never copied
    // past the array.
    std::string big(AIS_MAX_MESSAGE_LEN * 2, 'w');
    AisBitstring wide(big.c_str());
    EXPECT_EQ(wide.GetBitCount(), AIS_MAX_MESSAGE_LEN * 6);
    EXPECT_EQ(wide.GetInt(AIS_MAX_MESSAGE_LEN * 6 - 5, 6), 63);
    EXPECT_EQ(wide.GetInt(AIS_MAX_MESSAGE_LEN * 6 + 1, 6), 0);
  }
};

class AisVdoMultipartApp : public BasicTest {
public:
  AisVdoMultipartApp() : BasicTest() { Work(); }
  void Work() override {
    // 12 fragments x 106 payload chars: the accumulated payload (1272) exceeds
    // AIS_MAX_MESSAGE_LEN (820) while every sentence stays under 128 chars.
    wxString accumulator;
    GenericPosDatEx gpd;
    AisError status = AIS_GENERIC_ERROR;
    for (int i = 1; i <= 12; i++) {
      std::string body = "!AIVDO,12," + std::to_string(i) + ",1,A," +
                         std::string(106, 'w') + ",0";
      unsigned char cs = 0;
      for (size_t k = 1; k < body.size(); k++) cs ^= (unsigned char)body[k];
      char hex[4];
      snprintf(hex, sizeof hex, "*%02X", cs);
      body += hex;
      status = g_pAIS->DecodeSingleVDO(wxString(body), &gpd, &accumulator);
    }
    EXPECT_EQ(status, AIS_NMEAVDX_TOO_LONG);
    EXPECT_TRUE(accumulator.IsEmpty());
  }
};

TEST(AIS, BitstringBounds) { AisBitstringApp app; }
TEST(AIS, MultipartVDOTooLong) { AisVdoMultipartApp app; }

class AisDseApp : public BasicTest {
public:
  AisDseApp() : BasicTest() { Work(); }

  static wxString WithChecksum(const std::string& body) {
    unsigned char cs = 0;
    for (size_t k = 1; k < body.size(); k++) cs ^= (unsigned char)body[k];
    char hex[4];
    snprintf(hex, sizeof hex, "*%02X", cs);
    return wxString(body + hex);
  }

  void Work() override {
    const int MMSI = 338040079;
    const std::string dsc =
        "$CDDSC,12,3380400790,12,06,00,1423108312,2019,,,S,E";

    // Station information whose two-digit codes are outside the ITU-R M.825
    // table (0..41) must be skipped, not used as an index ...
    g_pAIS->DecodeN0183(WithChecksum(dsc));
    // ... as are a non-digit pair ("1Z") and an odd trailing character.
    g_pAIS->DecodeN0183(
        WithChecksum("$CDDSE,1,1,A,338040079,04,11451289131Z1"));
    auto found = g_pAIS->GetTargetList().find(MMSI);
    ASSERT_NE(found, g_pAIS->GetTargetList().end());
    EXPECT_EQ(std::string(found->second->ShipName), "ABC");

    // A name longer than SHIP_NAME_LEN is truncated and stays terminated;
    // the neighbouring ShipNameExtension is not written.
    std::string long_name = "$CDDSE,1,1,A,338040079,04,";
    for (int i = 0; i < 49; i++) long_name += "12";
    g_pAIS->DecodeN0183(WithChecksum(dsc));
    g_pAIS->DecodeN0183(WithChecksum(long_name));
    found = g_pAIS->GetTargetList().find(MMSI);
    ASSERT_NE(found, g_pAIS->GetTargetList().end());
    EXPECT_EQ(strnlen(found->second->ShipName, SHIP_NAME_LEN),
              (size_t)SHIP_NAME_LEN - 1);
    EXPECT_EQ(std::string(found->second->ShipName),
              std::string(SHIP_NAME_LEN - 1, 'B'));
    EXPECT_EQ(found->second->ShipNameExtension[0], '\0');
  }
};

TEST(AIS, DseExpansion) { AisDseApp app; }

TEST(Navmsg, ActiveMessages) { NavMsgApp app; }

#if API_VERSION_MINOR > 18
TEST(PluginApi, SignalK) { SignalKApp app; }
#endif

#ifdef HAVE_UNISTD_H
TEST(Instance, StdInstanceChk) { StdInstanceTest check; }
#endif

// #if !defined(FLATPAK) && defined(__unix__) && !defined(OCPN_DISTRO_BUILD)
#ifdef __unix__
TEST(IpcClient, IpcGetEndpoint) { IpcGetEndpoint run_test; }

TEST(IpcClient, Raise) { CliRaise run_test; }

TEST(IpcClient, Open) { IpcOpen run_test; }

TEST(Plugin, Basic) { PluginMsgApp app; }

#endif  // __unix__

TEST(FormatTime, Basic) {
  wxTimeSpan span(0, 0, 7200, 0);
  auto s = formatTimeDelta(span).ToStdString();
  EXPECT_EQ(s, " 2H  0M");
  span = wxTimeSpan(1, 60, 0, 0);
  span += wxTimeSpan(0, 0, 0, 10);
  s = formatTimeDelta(span).ToStdString();
  EXPECT_EQ(s, " 2H  0M");
  s = formatTimeDelta(wxLongLong(7184));
  EXPECT_EQ(s, " 2H  0M");
  s = formatTimeDelta(wxLongLong(123));
  EXPECT_EQ(s, " 2M  3S");
  s = formatTimeDelta(wxLongLong(120));
  EXPECT_EQ(s, " 2M  0S");
  s = formatTimeDelta(wxLongLong(110));
  EXPECT_EQ(s, " 1M 50S");
}

TEST(SemanticVersion, Basic) {
  std::string v1 = SemanticVersion::parse("v1.2.3").to_string();
  std::string v2 = SemanticVersion::parse("1.2.4").to_string();
  EXPECT_EQ(v1, "1.2.3");
  EXPECT_TRUE(v2 > v1);
  EXPECT_FALSE(v2 == v1);
  v2 = SemanticVersion::parse("1.2.3-1").to_string();
  EXPECT_TRUE(v2 > v1);
  v2 = SemanticVersion::parse("1.2.3").to_string();
  EXPECT_TRUE(v1 == v2);
}

TEST(Loopback, Exists) {
  MakeLoopbackDriver();
  bool found = false;
  for (const auto& handle : GetActiveDrivers()) {
    const auto& attributes = GetAttributes(handle);
    if (attributes.find("protocol") == attributes.end()) continue;
    if (attributes.at("protocol") != "loopback") continue;
    found = true;
    break;
  }
  EXPECT_TRUE(found);
}
TEST(Loopback, N0183) {
  Loopback0183App app;
  EXPECT_TRUE(s_result == "$PMCAG,900,3-D,L*5B");
  EXPECT_TRUE(s_bus == NavAddr::Bus::N0183);
  EXPECT_TRUE(s_result3 == "TCP:signalk.stupan.se:10114");
}

TEST(Loopback, N2000) {
  s_result = "";
  int_result0 = -1;
  Loopback2000App app;
  EXPECT_TRUE(
      s_result ==
      "93 13 02 02 f8 01 ff 7f ff ff ff ff 08 00 fc ff ff 00 00 ff ff 55 ");
  EXPECT_TRUE(s_bus == NavAddr::Bus::N2000);
  EXPECT_TRUE(s_result2 == "129026");
  EXPECT_TRUE(s_result3 == "TCP:signalk.stupan.se:1455");
}

TEST(Loopback, BadN2000) {
  s_result = "";
  LoopbackBad2000App app;
  EXPECT_TRUE(s_result == "");
}

TEST(Loopback, SignalK) {
  s_result = "";
  int_result0 = -1;
  LoopbackSignalkApp app;
  EXPECT_TRUE(s_result == "vessels.urn:mrn:imo:mmsi:265599691");
  EXPECT_TRUE(s_result3 == "signalk.stupan.se:3000");
  EXPECT_TRUE(s_bus == NavAddr::Bus::Signalk);
  bool failed = false;
  try {
    nlohmann::json root = nlohmann::json::parse(s_result2);
  } catch (nlohmann::json::exception&) {
    failed = true;
  }
  EXPECT_FALSE(failed);
}

TEST(Loopback, BadInput) {
  auto ptr0 = LoopbackDriver::ParsePluginMessage("");
  ASSERT_FALSE(bool(ptr0));
  auto ptr1 = LoopbackDriver::ParsePluginMessage("foo bar");
  ASSERT_FALSE(bool(ptr1));
  auto ptr2 = LoopbackDriver::ParsePluginMessage("PMCAG,900,3-D,L*5B");
  ASSERT_FALSE(bool(ptr2));
  auto ptr3 = LoopbackDriver::ParsePluginMessage("$PMCAG,900,3-D,L*5B");
  ASSERT_FALSE(bool(ptr3));
  auto ptr4 = LoopbackDriver::ParsePluginMessage("source $PMCAG,900,3-D,L*5B");
  ASSERT_FALSE(bool(ptr4));
  auto ptr5 =
      LoopbackDriver::ParsePluginMessage("foo type source $PMCAG,900,3-D,L*5B");
  ASSERT_FALSE(bool(ptr5));
  auto ptr6 = LoopbackDriver::ParsePluginMessage(
      "nmea0183 type source $PMCAG,900,3-D,L*5B");
  ASSERT_TRUE(bool(ptr6));
}

TEST(Loopback, n2k) {
  auto ptr0 = LoopbackDriver::ParsePluginMessage(
      "NMEA2000 foo 12 "
      "93 13 02 0 f8 6 ff 7f ff");
  std::vector<unsigned char> expected = {0x93, 0x13, 0x02, 0,   0xf8,
                                         0x6,  0xff, 0x7f, 0xff};
  auto n2kptr = std::static_pointer_cast<const Nmea2000Msg>(ptr0);
  ASSERT_TRUE(n2kptr);
  ASSERT_TRUE(n2kptr->payload == expected);
  ASSERT_TRUE(n2kptr->PGN.to_string() == "12");
  ASSERT_TRUE(n2kptr->source->iface == "foo");
}

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "model/comm_drv_n2k_net.h"
#include "model/idents.h"

static std::vector<uint8_t> R2Hex(const std::string& s) {
  std::vector<uint8_t> v;
  for (size_t i = 0; i + 1 < s.size(); i += 2)
    v.push_back(static_cast<uint8_t>(std::stoi(s.substr(i, 2), nullptr, 16)));
  return v;
}

// Each datagram goes through a fresh UDP NMEA 2000 driver the way the socket
// event loop delivers it; complete PGN 129025 messages are recorded.
class N2kNetApp : public BasicTest {
public:
  explicit N2kNetApp(std::vector<std::vector<uint8_t>> dgrams)
      : BasicTest(), m_dgrams(std::move(dgrams)) {
    Work();
  }
  void Work() override {
    listener.Listen(Nmea2000Msg(static_cast<uint64_t>(129025)), this, EVT_FOO);
    Bind(EVT_FOO, [&](ObservedEvt ev) {
      auto m = std::static_pointer_cast<const Nmea2000Msg>(ev.GetSharedPtr());
      data_len.push_back(m->payload.size() > 12 ? m->payload[12] : -1);
    });
    const int port = 47912;
    for (const auto& d : m_dgrams) {
      ConnectionParams params;
      params.type = NETWORK;
      params.net_protocol = UDP;
      params.data_protocol = PROTO_NMEA2000;
      params.network_address = "127.0.0.1";
      params.network_port = port;
      params.direction = PortDirection::kInput;
      auto drv = std::make_unique<CommDriverN2KNet>(&params,
                                                    NavMsgBus::GetInstance());
      ASSERT_TRUE(drv->GetSock());
      int tx = socket(AF_INET, SOCK_DGRAM, 0);
      sockaddr_in dst{};
      dst.sin_family = AF_INET;
      dst.sin_port = htons(port);
      dst.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      sendto(tx, d.data(), d.size(), 0, (const sockaddr*)&dst, sizeof dst);
      close(tx);
      // Loopback delivery is not synchronous: wait until the datagram can be
      // read, so the driver does not see an empty socket.
      pollfd pfd{drv->GetSock()->GetSocket(), POLLIN, 0};
      ASSERT_EQ(poll(&pfd, 1, 5000), 1);
      wxSocketEvent evt(DS_SOCKET_ID);
      evt.m_event = wxSOCKET_INPUT;
      evt.SetEventObject(drv->GetSock());
      drv->OnSocketEvent(evt);
      drv->ProcessPendingEvents();
      ProcessPendingEvents();
    }
  }
  std::vector<std::vector<uint8_t>> m_dgrams;
  std::vector<int> data_len;
  ObservableListener listener;
};

TEST(N2kNet, ActisenseRawShortFrame) {
  N2kNetApp app({R2Hex("100295050000000000001003")});
  EXPECT_TRUE(app.data_len.empty());
}

TEST(N2kNet, ActisenseN2kShortFrame) {
  N2kNetApp app({R2Hex("1002d01003")});
  EXPECT_TRUE(app.data_len.empty());
}

TEST(N2kNet, ActisenseNgtShortFrames) {
  N2kNetApp app({R2Hex("100293000001f8011003"), R2Hex("1002931003")});
  EXPECT_TRUE(app.data_len.empty());
}

TEST(N2kNet, ProductInfoShort) {
  std::string s = "A000000.000 04FF6 1F014 00\r\n";
  N2kNetApp app({std::vector<uint8_t>(s.begin(), s.end())});
  EXPECT_TRUE(app.data_len.empty());
}

TEST(N2kNet, ActisenseN2kDataLength) {
  N2kNetApp app(
      {R2Hex("1002d01500ff0401f80900684c1b00a074eb14f89052d2881003")});
  ASSERT_EQ(app.data_len.size(), 1u);
  EXPECT_EQ(app.data_len[0], 8);  // 8 data bytes, not the 22-byte frame size
}
#endif  // _WIN32
