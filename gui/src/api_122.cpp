/**************************************************************************
 *   Copyright (C) 2024 by David S. Register                               *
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
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 * \file
 *
 * ocpn_plugin.h HostApi122 implementation
 */

#include <wx/app.h>

#include "ocpn_plugin.h"
#include "chart_safety_api.h"

#include "ocpn-nlohmann/json.hpp"
#include "observable/observable.h"

#include "model/comm_navmsg.h"
#include "model/comm_navmsg_bus.h"

// FIXME (leamas) find new home.
std::unique_ptr<HostApi> GetHostApi() {
  auto impl = dynamic_cast<Api122Impl*>(wxTheApp);
  assert(impl && "wxTheApp does not implement Api122Impl");
  return ocpn::chart_safety::MakeHostApi(impl);
}

void HostApi122::RegisterApiEventCallback(
    const std::string& plugin_name, std::function<void(EventType)> callback) {
  auto impl = dynamic_cast<Api122Impl*>(wxTheApp);
  assert(impl && "wxTheApp does not implement Api122Impl");
  impl->RegisterApiEventCallback(plugin_name, callback);
}

std::string HostApi122::GetSignalkPayload(ObservedEvt ev) {
  auto msg = obs::UnpackEvtPointer<SignalkMsg>(ev);
  nlohmann::json root;
  root["Data"] = msg->raw_message;
  root["Context"] = msg->context;
  root["ContextSelf"] = msg->context_self;
  return root.dump();
}

const std::set<std::string>& HostApi122::GetActiveMessages() {
  return NavMsgBus::GetInstance().GetActiveMessages();
}

std::string HostApi123::GetN0183Source(NMEA0183Id id, ObservedEvt ev) {
  auto msg = obs::UnpackEvtPointer<Nmea0183Msg>(ev);
  return msg->source->to_string();
}
