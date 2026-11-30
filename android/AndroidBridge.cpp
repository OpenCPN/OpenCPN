//
// Created by dsr on 4/29/26.
//
#include "AndroidBridge.h"
#include "androidUTIL.h"

#include <QtAndroidExtras/QAndroidJniObject>
#include <QtAndroidExtras/QAndroidJniEnvironment>

#include "qdebug.h"

extern nlohmann::json dispatchSyncQuery(nlohmann::json query);

extern androidUtilHandler* g_androidUtilHandler;
extern bool g_appIsTerminating;

wxDEFINE_EVENT(wxEVT_ANDROID_JSON, wxThreadEvent);

static std::string ToUtf8(const wxString& value) {
  wxScopedCharBuffer utf8 = value.utf8_str();
  if (!utf8) return {};
  return std::string(utf8.data(), static_cast<size_t>(utf8.length()));
}

// Helpers to create JSON arguments cleanly
nlohmann::json MakeCommand0(int seq, const std::string& cmd) {
  return {
      {"cmd", cmd},
      {"seq", seq},
  };
}

nlohmann::json MakeCommand1(int seq, const std::string& cmd,
                            const std::string& key1,
                            const nlohmann::json& value1) {
  return {{"cmd", cmd}, {"seq", seq}, {key1, value1}};
}

nlohmann::json MakeCommand2(int seq, const std::string& cmd,
                            const std::string& key1,
                            const nlohmann::json& value1,
                            const std::string& key2,
                            const nlohmann::json& value2) {
  return {
      {"cmd", cmd},
      {"seq", seq},
      {key1, value1},
      {key2, value2},
  };
}

// The following two methods may pass UTF-8 characters in parameter "value-n"
//  Use special processing to ensure correct JSON contents.

nlohmann::json MakeCommand3(int seq, const std::string& cmd,
                            const std::string& key1, const wxString& value1,
                            const std::string& key2, const wxString& value2,
                            const std::string& key3, const wxString& value3) {
  return {{"cmd", cmd},
          {"seq", seq},
          {key1, ToUtf8(value1)},
          {key2, ToUtf8(value2)},
          {key3, ToUtf8(value3)}};
}

nlohmann::json MakeCommand4(int seq, const std::string& cmd,
                            const std::string& key1, const wxString& value1,
                            const std::string& key2, const wxString& value2,
                            const std::string& key3, const wxString& value3,
                            const std::string& key4, const wxString& value4) {
  return {{"cmd", cmd},           {"seq", seq},
          {key1, ToUtf8(value1)}, {key2, ToUtf8(value2)},
          {key3, ToUtf8(value3)}, {key4, ToUtf8(value4)}};
}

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
        QAndroidJniObject::callObjectMethod(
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

    //qDebug() << "JNI RX:" << QString::fromStdString(response);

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
  if (g_appIsTerminating) return {};

  try {
    std::string payload = msg.dump();

    // qDebug() << "JNI TX:" << QString::fromStdString(payload);

    QAndroidJniObject jPayload =
        QAndroidJniObject::fromString(QString::fromStdString(payload));

#if 0
    QAndroidJniObject jResult = QAndroidJniObject::callObjectMethod(
        "org/opencpn/AndroidBridge", "dispatchCommand",
        "(Ljava/lang/String;)Ljava/lang/String;", jPayload.object<jstring>());
#else
    // Obtain current activity
    QAndroidJniObject activity = QtAndroid::androidActivity();

    if (!activity.isValid()) {
      qDebug() << "JNI ERROR: invalid activity";
      return {};
    }

    // Get AppController instance
    QAndroidJniObject controller = activity.callObjectMethod(
        "getAppController", "()Lorg/opencpn/AppController;");

    if (!controller.isValid()) {
      qDebug() << "JNI ERROR: invalid controller";
      return {};
    }

    QAndroidJniObject bridge = controller.callObjectMethod(
        "getBridge", "()Lorg/opencpn/AndroidBridge;");

    if (!bridge.isValid()) {
      qDebug() << "JNI ERROR: invalid bridge";
      return {};
    }

    // Call instance method on bridger
    QAndroidJniObject jResult = bridge.callObjectMethod(
        "dispatchCommand", "(Ljava/lang/String;)Ljava/lang/String;",
        jPayload.object<jstring>());

    QAndroidJniEnvironment env;

    if (env->ExceptionCheck()) {
      env->ExceptionDescribe();
      env->ExceptionClear();

      qDebug() << "JNI EXCEPTION during dispatchCommand";
    }

#endif

    if (!jResult.isValid()) {
      qDebug() << "JNI ERROR: invalid Java result";

      return {{"status", "JNI_ERROR"}, {"message", "Invalid Java result"}};
    }

    std::string response = jResult.toString().toStdString();

    // qDebug() << "JNI RX:" << QString::fromStdString(response);

    return nlohmann::json::parse(response);

  } catch (const std::exception& e) {
    qDebug() << "JNI EXCEPTIONA:" << e.what();

    return {{"status", "EXCEPTION"}, {"message", e.what()}};
  }
}

void AndroidBridge::SendJson(const nlohmann::json& msg) {
  try {
    std::string payload = msg.dump();

    // qDebug() << "JNI TX:" << QString::fromStdString(payload);

    QAndroidJniObject jPayload =
        QAndroidJniObject::fromString(QString::fromStdString(payload));

    // Obtain current activity
    QAndroidJniObject activity = QtAndroid::androidActivity();

    if (!activity.isValid()) {
      qDebug() << "JNI ERROR: invalid activity";
      return;
    }

    // Get AppController instance
    QAndroidJniObject controller = activity.callObjectMethod(
        "getAppController", "()Lorg/opencpn/AppController;");

    if (!controller.isValid()) {
      qDebug() << "JNI ERROR: invalid controller";
      return;
    }

    QAndroidJniObject bridge = controller.callObjectMethod(
        "getBridge", "()Lorg/opencpn/AndroidBridge;");

    if (!bridge.isValid()) {
      qDebug() << "JNI ERROR: invalid bridge";
      return;
    }

    // Call instance method on bridge
    bridge.callMethod<void>("dispatchSendCommand", "(Ljava/lang/String;)V",
                            jPayload.object<jstring>());

    QAndroidJniEnvironment env;

    if (env->ExceptionCheck()) {
      env->ExceptionDescribe();
      env->ExceptionClear();

      qDebug() << "JNI EXCEPTION during dispatchPostCommand";
    }

  } catch (const std::exception& e) {
    qDebug() << "JNI EXCEPTION:" << e.what();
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
//  Java -> C++ inbound event entry point
//  Events will be enqueued on wx event queue, handled in order
//---------------------------------------------------------
extern "C" JNIEXPORT void JNICALL Java_org_opencpn_OCPNNativeLib_postJsonEvent(
    JNIEnv* env, jobject thiz, jstring payload) {
  if (g_appIsTerminating) return;
  if (!g_androidUtilHandler) return;

  if (!payload) {
    qDebug() << "JNI EVENT ERROR: null payload";
    return;
  }

  // Ensure UTF-8 characters convert correctly from JString to std::string
  QString qjson = QAndroidJniObject(payload).toString();
  QByteArray utf8 = qjson.toUtf8();

  std::string jsonText(utf8.constData(), static_cast<size_t>(utf8.size()));

  wxThreadEvent* event = new wxThreadEvent(wxEVT_ANDROID_JSON);

  //  Embed the scrubbed JSON serialized string
  event->SetString(wxString::FromUTF8(jsonText.c_str()));

  // Queue the event to wx event queue
  wxQueueEvent(g_androidUtilHandler, event);
}

// Java -> native synchronous query.
//
// CONTRACT:
//   - Must be read-only.
//   - Must not modify native application state.
//   - Must not post wx events.
//   - Must not wait for the wx event loop.
//   - Must complete quickly.
//   - Must be safe to call from the Java/UI thread.
extern "C" JNIEXPORT jstring JNICALL Java_org_opencpn_OCPNNativeLib_SyncQuery(
    JNIEnv* env, jobject thiz, jstring payload) {
  if (g_appIsTerminating || !payload) return env->NewStringUTF("{}");

  const char* utf = env->GetStringUTFChars(payload, nullptr);
  if (!utf) return env->NewStringUTF("{}");

  std::string jsonText(utf);
  env->ReleaseStringUTFChars(payload, utf);
  try {
    nlohmann::json query = nlohmann::json::parse(jsonText);
    nlohmann::json json_result = dispatchSyncQuery(query);

    std::string sresult = json_result.dump();
    return env->NewStringUTF(sresult.c_str());
  } catch (const std::exception& e) {
    qDebug() << "SyncQuery exception:" << e.what();
    return env->NewStringUTF("{}");
  }
}
