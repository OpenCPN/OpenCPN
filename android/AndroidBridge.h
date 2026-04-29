//
// Created by dsr on 4/29/26.
//

#ifndef OPENCPN_ANDROIDBRIDGE_H
#define OPENCPN_ANDROIDBRIDGE_H

#include <string>
#include "json.hpp"

extern nlohmann::json MakeCommand(const std::string& cmd);

class AndroidBridge {
public:
  static AndroidBridge* s_instance;
  static AndroidBridge& GetInstance();

  static bool Initialize();

  static nlohmann::json CallJson(const nlohmann::json& msg);

  // Legacy entry points
  static std::string Call(const nlohmann::json& msg);
};

#endif  // OPENCPN_ANDROIDBRIDGE_H
