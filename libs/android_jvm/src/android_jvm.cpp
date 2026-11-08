/***************************************************************************
 *   Copyright (C) 2015-2023 by David S. Register                          *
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
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 **************************************************************************/

/**
 *  \file
 *  Singleton Android Java JVM interface implementation
 */

#include <string>
#include <wx/string.h>
#include <QString>
#include <QDebug>

#include "android_jvm.h"


JavaVM* java_vm;

jint JNI_OnLoad(JavaVM *vm, void *reserved) {
  java_vm = vm;
  return JNI_VERSION_1_6;
}

bool CheckPendingJNIException() {
  if (!java_vm) return false;

  JNIEnv *jenv;

  if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) return true;

  if ((jenv)->ExceptionCheck() == JNI_TRUE) {
    // Handle exception here.
    (jenv)->ExceptionDescribe();  // writes to logcat
    (jenv)->ExceptionClear();

    return false;  // There was a pending exception, but cleared OK
                   // interesting discussion:
                   // http://blog.httrack.com/blog/2013/08/23/catching-posix-signals-on-android/
  }

  return false;
}

#include <QtAndroidExtras/QAndroidJniObject>
#include <QtAndroidExtras/QtAndroid>

wxString jni_buildSVGIcon(const wxString& inFile,
                         const wxString& outFile,
                         int width,
                         int height)
{
  JNIEnv *jenv;
  if (java_vm->GetEnv((void **)&jenv, JNI_VERSION_1_6) != JNI_OK) {
    qDebug() << "GetEnv failed.";
    return _T("jenv Error");
  }

  if (!QtAndroid::androidContext().isValid()) {
    qWarning() << "No Android context!";
    return "NOK";
  }

  QAndroidJniObject context = QtAndroid::androidContext();

  wxCharBuffer p1b = inFile.ToUTF8();
  QString p1 = QString::fromStdString(inFile.ToStdString());

  wxCharBuffer p2b = outFile.ToUTF8();
  QString p2 = QString::fromStdString(outFile.ToStdString());

  QAndroidJniObject jIn = QAndroidJniObject::fromString(p1);
  QAndroidJniObject jOut = QAndroidJniObject::fromString(p2);

  QAndroidJniObject result = QAndroidJniObject::callStaticObjectMethod(
      "org/opencpn/AndroidGraphicsUtil",
      "buildSVGIcon",
      "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;II)Ljava/lang/String;",
      context.object<jobject>(),
      jIn.object<jstring>(),
      jOut.object<jstring>(),
      width,
      height
  );

  if (!result.isValid())
    return "NOK";

  if (CheckPendingJNIException()) return _T("NOK");

  wxString return_string;
  jstring s = result.object<jstring>();

  if ((jenv)->GetStringLength(s)) {
    const char *ret_string = (jenv)->GetStringUTFChars(s, NULL);
    return_string = wxString(ret_string, wxConvUTF8);
  }

  return return_string;
}
