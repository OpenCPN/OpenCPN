/***************************************************************************
 *   Copyright (C) 2026 by OpenCPN developer team                          *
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
 * Register the system plugins linked into the iOS app, see
 * buildios/ios-plugins.cmake.
 */

#include "model/builtin_plugins.h"

class opencpn_plugin;

#define IOS_PLUGIN_FACTORIES(name)                    \
  extern "C" opencpn_plugin* name##_create_pi(void*); \
  extern "C" void name##_destroy_pi(opencpn_plugin*);

IOS_PLUGIN_FACTORIES(chartdldr_pi)
IOS_PLUGIN_FACTORIES(dashboard_pi)
IOS_PLUGIN_FACTORIES(grib_pi)
IOS_PLUGIN_FACTORIES(wmm_pi)

namespace {

/** Registers the plugins before main() runs. */
struct IosPluginRegistrar {
  IosPluginRegistrar() {
    RegisterBuiltinPlugin({"libchartdldr_pi.dylib", chartdldr_pi_create_pi,
                           chartdldr_pi_destroy_pi});
    RegisterBuiltinPlugin({"libdashboard_pi.dylib", dashboard_pi_create_pi,
                           dashboard_pi_destroy_pi});
    RegisterBuiltinPlugin(
        {"libgrib_pi.dylib", grib_pi_create_pi, grib_pi_destroy_pi});
    RegisterBuiltinPlugin(
        {"libwmm_pi.dylib", wmm_pi_create_pi, wmm_pi_destroy_pi});
  }
};

const IosPluginRegistrar kRegistrar;

}  // namespace
