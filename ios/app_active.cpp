/**************************************************************************
 *   Copyright (C) 2026 by Xander Burchartz                                *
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
 ***************************************************************************/

/**
 * \file
 *
 * iOS: wait until iOS reports the app active before OpenCPN makes its
 * windows.
 *
 * Started from the home screen, OpenCPN makes its main window while iOS is
 * still bringing the app to the front. OpenGL ES is not allowed then, and the
 * window stays black. Waiting alone does not work either: without a window on
 * screen the app never becomes active. So a plain window without OpenGL is
 * shown, the event loop runs until the app is active, and that window goes
 * away before OpenCPN makes its own windows.
 */

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QWidget>

#include <wx/log.h>
#include <wx/sizer.h>

#include "model/ios_hooks.h"

void ocpnios_WaitUntilActive() {
  // wxWidgets 3.3 reports sizer flags it ignores at every start; the OpenCPN
  // dialogs are written for wxWidgets 3.2.
  wxSizerFlags::DisableConsistencyChecks();
  if (QGuiApplication::applicationState() == Qt::ApplicationActive) return;

  QElapsedTimer timer;
  timer.start();
  QWidget placeholder;
  placeholder.setAutoFillBackground(true);
  placeholder.showFullScreen();
  // A real event loop, as in QDialog::exec(); with a processEvents() loop the
  // app stayed inactive.
  QEventLoop loop;
  QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, &loop,
                   [&loop](Qt::ApplicationState state) {
                     if (state == Qt::ApplicationActive) loop.quit();
                   });
  if (QGuiApplication::applicationState() != Qt::ApplicationActive) loop.exec();
  placeholder.hide();
  QCoreApplication::processEvents();
  wxLogMessage("iOS: waited %lld ms until the app was active",
               static_cast<long long>(timer.elapsed()));
}
