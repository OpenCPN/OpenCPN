//
// Created by dsr on 4/29/26.
//

#ifndef OPENCPN_ANDROIDBRIDGE_H
#define OPENCPN_ANDROIDBRIDGE_H

#include <string>
#include "json.hpp"
#include <wx/event.h>

wxDECLARE_EVENT(wxEVT_ANDROID_JSON, wxThreadEvent);

// Helpers to create JSON arguments cleanly
extern nlohmann::json MakeCommand(int seq, const std::string& cmd);

extern nlohmann::json MakeCommand(int seq, const std::string& cmd,
                                  const std::string& key1,
                                  const nlohmann::json& value1);

extern nlohmann::json MakeCommand(int seq, const std::string& cmd,
                                  const std::string& key1,
                                  const nlohmann::json& value1,
                                  const std::string& key2,
                                  const nlohmann::json& value2);

extern nlohmann::json MakeCommand(int seq, const std::string& cmd,
                                  const std::string& key1,
                                  const nlohmann::json& value1,
                                  const std::string& key2,
                                  const nlohmann::json& value2,
                                  const std::string& key3,
                                  const nlohmann::json& value3);

extern nlohmann::json MakeCommand(
    int seq, const std::string& cmd, const std::string& key1,
    const nlohmann::json& value1, const std::string& key2,
    const nlohmann::json& value2, const std::string& key3,
    const nlohmann::json& value3, const std::string& key4,
    const nlohmann::json& value4);

//------------------------------------------------------------
class AndroidBridge {
public:
  static AndroidBridge* s_instance;
  static AndroidBridge& GetInstance();

  static bool Initialize();

  static nlohmann::json CallJson(const nlohmann::json& msg);
  static void SendJson(const nlohmann::json& msg);

  // Legacy entry points
  static std::string Call(const nlohmann::json& msg);
};

#endif  // OPENCPN_ANDROIDBRIDGE_H
