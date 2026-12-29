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
 * iOS: colours of the interface around the chart.
 *
 * Qt draws the main window and the status bar itself, so they do not follow
 * OpenCPN's colour scheme; at night they stayed bright white, and so did the
 * iOS status bar with the clock and the battery.
 */

#import <UIKit/UIKit.h>
#import <objc/runtime.h>

#include <QApplication>
#include <QString>
#include <QWidget>

#include "ui_look.h"

#if __has_feature(objc_arc)
#error "ui_look.mm uses manual reference counting"
#endif

static int s_look = kUiLight;

bool IosSystemDark() {
  // The app's windows carry a style override (below): read the scene.
  for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:[UIWindowScene class]]) continue;
    return ((UIWindowScene*)scene).traitCollection.userInterfaceStyle ==
           UIUserInterfaceStyleDark;
  }
  return UIScreen.mainScreen.traitCollection.userInterfaceStyle ==
         UIUserInterfaceStyleDark;
}

// In dusk and night the iOS status bar is hidden: its clock and battery are
// white and cannot be dimmed. Qt's view controller decides whether the bar
// shows; its answer is extended once here.
static void HideStatusBarInDark() {
  static bool done = false;
  if (done) return;
  Class cls = NSClassFromString(@"QIOSViewController");
  if (!cls) return;
  SEL sel = @selector(prefersStatusBarHidden);
  Method m = class_getInstanceMethod(cls, sel);
  if (!m) return;
  done = true;
  using Fn = BOOL (*)(id, SEL);
  static Fn original = (Fn)method_getImplementation(m);
  IMP mine = imp_implementationWithBlock(^BOOL(id self_) {
    return s_look >= kUiDusk || original(self_, sel);
  });
  // Added to the class if it only inherits the method, so that other view
  // controllers keep theirs.
  if (!class_addMethod(cls, sel, mine, method_getTypeEncoding(m)))
    method_setImplementation(m, mine);
}

void IosApplyUiLook(QWidget* main_window, OcpnIosUiLook look) {
  if (!main_window) return;
  s_look = look;
  const bool dark = look != kUiLight;
  const QColor bg = look == kUiLight  ? QColor(235, 235, 235)
                    : look == kUiDark ? QColor(28, 28, 30)
                    : look == kUiDusk ? QColor(20, 20, 22)
                                      : QColor(0, 0, 0);
  const QColor fg = look == kUiLight  ? QColor(0, 0, 0)
                    : look == kUiDark ? QColor(255, 255, 255)
                    : look == kUiDusk ? QColor(141, 141, 147)
                                      : QColor(90, 90, 90);

  // On the main window; Qt passes the rules on to the status bar. Setting a
  // style sheet lays out all windows again, so only when it changes.
  const QString sheet =
      QString(
          "QMainWindow { background-color: %1; }"
          " QStatusBar { background-color: %1; }"
          " QStatusBar QLabel { color: %2; }")
          .arg(bg.name(), fg.name());
  if (main_window->styleSheet() != sheet) main_window->setStyleSheet(sheet);

  // The iOS status bar: light text on a dark interface, none in the dark.
  HideStatusBarInDark();
  const UIUserInterfaceStyle style =
      dark ? UIUserInterfaceStyleDark : UIUserInterfaceStyleLight;
  for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:[UIWindowScene class]]) continue;
    for (UIWindow* w in ((UIWindowScene*)scene).windows) {
      w.overrideUserInterfaceStyle = style;
      [w.rootViewController setNeedsStatusBarAppearanceUpdate];
    }
  }
}
