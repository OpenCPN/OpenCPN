// SPDX-License-Identifier: GPL-2.0-or-later
#include <stdlib.h>

#include <chrono>
#include <string>

#include <gio/gio.h>
#include <gtest/gtest.h>

#include <wx/app.h>
#include <wx/event.h>

#include "model/sys_events.h"
#include "model/usb_watch_daemon.h"
#include "observable/observable.h"

using namespace std::literals::chrono_literals;

/** Fake systemd on a private bus, counts the resulting notifications. */
class LinuxUsbWatch : public ::testing::Test {
protected:
  LinuxUsbWatch() {
    m_listener.Init(SystemEvents::GetInstance().evt_dev_change,
                    [&](ObservedEvt&) { m_count++; });
    m_conn = g_dbus_connection_new_for_address_sync(
        getenv("DBUS_SYSTEM_BUS_ADDRESS"),
        static_cast<GDBusConnectionFlags>(
            G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
            G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION),
        nullptr, nullptr, nullptr);
    GVariant* reply = g_dbus_connection_call_sync(
        m_conn, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "RequestName",
        g_variant_new("(su)", "org.freedesktop.systemd1", 0), nullptr,
        G_DBUS_CALL_FLAGS_NONE, -1, nullptr, nullptr);
    g_variant_unref(reply);
    UsbWatchDaemon::GetInstance().Start();  // Shared, as in the application
    Pump(200ms);                            // Let the subscriptions settle
  }

  ~LinuxUsbWatch() {
    g_dbus_connection_close_sync(m_conn, nullptr, nullptr);
    g_object_unref(m_conn);
  }

  void Emit(const char* signal, const std::string& unit, int count) {
    for (int i = 0; i < count; i++) {
      g_dbus_connection_emit_signal(
          m_conn, nullptr, "/org/freedesktop/systemd1",
          "org.freedesktop.systemd1.Manager", signal,
          g_variant_new("(so)", unit.c_str(), "/org/freedesktop/systemd1/unit"),
          nullptr);
    }
    g_dbus_connection_flush_sync(m_conn, nullptr, nullptr);
  }

  /** Run glib and wx event processing. */
  void Pump(std::chrono::milliseconds duration) {
    const auto end = std::chrono::steady_clock::now() + duration;
    while (std::chrono::steady_clock::now() < end) {
      while (g_main_context_iteration(nullptr, false));
      wxTheApp->ProcessPendingEvents();
      g_usleep(1000);
    }
  }

  int m_count = 0;

private:
  obs::Listener m_listener;
  GDBusConnection* m_conn;
};

TEST_F(LinuxUsbWatch, MergesBurst) {
  Emit("UnitRemoved", "dev-ttyUSB0.device", 500);
  Emit("UnitNew", "dev-ttyUSB0.device", 500);
  Pump(1500ms);
  EXPECT_GE(m_count, 1);
  EXPECT_LE(m_count, 3);  // Bounded by elapsed time, not by signals

  const int count = m_count;
  Emit("UnitNew", "dev-ttyUSB1.device", 1);
  Pump(1000ms);
  EXPECT_EQ(m_count, count + 1);
}

TEST_F(LinuxUsbWatch, IgnoresOtherUnits) {
  Emit("UnitNew", "cups.service", 10);
  Emit("UnitRemoved", "session-1.scope", 10);
  Pump(1000ms);
  EXPECT_EQ(m_count, 0);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  GTestDBus* bus = g_test_dbus_new(G_TEST_DBUS_NONE);
  g_test_dbus_up(bus);
  setenv("DBUS_SYSTEM_BUS_ADDRESS", g_test_dbus_get_bus_address(bus), true);
  wxAppConsole app;
  const int result = RUN_ALL_TESTS();
  g_test_dbus_stop(bus);
  return result;
}
