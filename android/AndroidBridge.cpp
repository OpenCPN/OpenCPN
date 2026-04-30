//
// Created by dsr on 4/29/26.
//
#include "AndroidBridge.h"
#include "androidUTIL.h"

#include <QtAndroidExtras/QAndroidJniObject>
#include <QtAndroidExtras/QAndroidJniEnvironment>

#include "qdebug.h"

// Helpers to create JSON arguments cleanly
nlohmann::json MakeCommand(const std::string& cmd) { return {{"cmd", cmd}}; }

/*
nlohmann::json MakeCommand(
    const std::string& cmd,
    const std::string& key1,
    const nlohmann::json& value1)
{
  return {
      {"cmd", cmd},
      {key1, value1}
  };
}

nlohmann::json MakeCommand(
    const std::string& cmd,
    const std::string& key1,
    const nlohmann::json& value1,
    const std::string& key2,
    const nlohmann::json& value2)
{
  return {
      {"cmd", cmd},
      {key1, value1},
      {key2, value2}
  };
}
*/

AndroidBridge* AndroidBridge::s_instance = nullptr;

AndroidBridge& AndroidBridge::GetInstance() {
  if (!s_instance) s_instance = new AndroidBridge();
  return *s_instance;
}

bool AndroidBridge::Initialize() { return true; }

#if 0
std::string AndroidBridge::Call(const nlohmann::json& msg){
    std::string payload = msg.dump();
    qDebug() << "JNI TX:" << QString::fromStdString(payload);

    QAndroidJniObject jPayload =
        QAndroidJniObject::fromString(
            QString::fromStdString(payload));

    QAndroidJniObject result =
        QAndroidJniObject::callStaticObjectMethod(
            "org/opencpn/AndroidBridge",
            "dispatchCommand",
            "(Ljava/lang/String;)Ljava/lang/String;",
            jPayload.object<jstring>());

    if (!result.isValid()) {

      qDebug() << "JNI ERROR: invalid result";

      return R"({"status":"JNI_ERROR"})";
    }

    std::string response =
        result.toString().toStdString();

    qDebug() << "JNI RX:" << QString::fromStdString(response);

    try {

      auto obj = nlohmann::json::parse(response);

      if (obj.contains("payload"))
        return obj["payload"].get<std::string>();

      return "";

    } catch (...) {

      qDebug() << "JNI ERROR: invalid JSON response";

      return "";
    }
}
#endif

//---------------------------------------------------------
// Core transport: JSON -> JSON
//---------------------------------------------------------

nlohmann::json AndroidBridge::CallJson(const nlohmann::json& msg) {
  try {
    std::string payload = msg.dump();

    qDebug() << "JNI TX:" << QString::fromStdString(payload);

    QAndroidJniObject jPayload =
        QAndroidJniObject::fromString(QString::fromStdString(payload));

    QAndroidJniObject jResult = QAndroidJniObject::callStaticObjectMethod(
        "org/opencpn/AndroidBridge", "dispatchCommand",
        "(Ljava/lang/String;)Ljava/lang/String;", jPayload.object<jstring>());

    if (!jResult.isValid()) {
      qDebug() << "JNI ERROR: invalid Java result";

      return {{"status", "JNI_ERROR"}, {"message", "Invalid Java result"}};
    }

    std::string response = jResult.toString().toStdString();

    qDebug() << "JNI RX:" << QString::fromStdString(response);

    return nlohmann::json::parse(response);

  } catch (const std::exception& e) {
    qDebug() << "JNI EXCEPTION:" << e.what();

    return {{"status", "EXCEPTION"}, {"message", e.what()}};
  }
}

//---------------------------------------------------------
// Convenience wrappers
//---------------------------------------------------------

//---------------------------------------------------------
// JSON -> string payload
//---------------------------------------------------------

std::string AndroidBridge::Call(const nlohmann::json& msg) {
  nlohmann::json result = CallJson(msg);

  if (!result.contains("status")) return "";

  if (result["status"] != "OK") return "";

  if (!result.contains("payload")) return "";

  try {
    return result["payload"].get<std::string>();

  } catch (...) {
    return "";
  }
}

//========================================================================
// Symetric handler/dispatcher for calls from Java to core c++

// #include <jni.h>
// #include <QDebug>
// #include <QString>

// #include <json.hpp>

using json = nlohmann::json;

//---------------------------------------------------------
// Java -> C++ inbound event entry point
//---------------------------------------------------------
extern "C" JNIEXPORT void JNICALL Java_org_opencpn_OCPNNativeLib_postJsonEvent(
    JNIEnv* env, jobject thiz, jstring payload) {
  if (!payload) {
    qDebug() << "JNI EVENT ERROR: null payload";
    return;
  }

  const char* utf = env->GetStringUTFChars(payload, nullptr);

  if (!utf) {
    qDebug() << "JNI EVENT ERROR: GetStringUTFChars failed";
    return;
  }

  std::string jsonText(utf);
  env->ReleaseStringUTFChars(payload, utf);
  qDebug() << "JNI EVENT RX:" << QString::fromStdString(jsonText);

  try {
    json event = json::parse(jsonText);
    std::string eventName = event.value("event", "");
    if (eventName.empty()) {
      qDebug() << "JNI EVENT ERROR: missing event name";
      return;
    }

    //-------------------------------------------------
    // Dispatch events here
    //-------------------------------------------------

    if (eventName == "onStart") {
      androidOnStart();
      return;
    }

    if (eventName == "onResume") {
      androidOnResume();
      return;
    }

    if (eventName == "onPause") {
      androidOnPause();
      return;
    }

    if (eventName == "onStop") {
      androidOnStop();
      return;
    }

    if (eventName == "onDestroy") {
      androidOnDestroy();
      return;
    }

    if (eventName == "rotationChanged") {
      int width = event.value("width", 0);
      int height = event.value("height", 0);
      qDebug() << "Rotation event:" << width << height;

      // TODO:
      // Route into core message bus
      // or direct handler

      return;
    }

    // Default, eventName not found
    qDebug() << "JNI EVENT WARNING: unknown event"
             << QString::fromStdString(eventName);

  } catch (const std::exception& e) {
    qDebug() << "JNI EVENT EXCEPTION:" << e.what();
  }
}
