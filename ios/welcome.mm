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
 * iOS: the welcome message (navigation warning) as an iOS alert.
 */

#import <UIKit/UIKit.h>

#include <QEventLoop>

#include <wx/intl.h>
#include <wx/log.h>
#include <wx/string.h>

#include "ios_gui_hooks.h"

#if __has_feature(objc_arc)
#error "welcome.mm uses manual reference counting"
#endif

static NSString* ToNSString(const wxString& s) {
  return [NSString stringWithUTF8String:s.utf8_str().data()];
}

// The message has line breaks for a desktop dialog. An alert wraps the text
// itself, so keep only the paragraphs.
static wxString Paragraphs(const wxString& message) {
  wxString text = message;
  text.Trim(false).Trim(true);
  text.Replace("\n\n", "\x01");
  text.Replace("\n", " ");
  text.Replace("\x01", "\n\n");
  return text;
}

bool ocpnios_ShowNavWarning(const wxString& title, const wxString& message) {
  UIWindowScene* scene = nil;
  for (UIScene* s in [UIApplication sharedApplication].connectedScenes) {
    if ([s isKindOfClass:[UIWindowScene class]]) {
      scene = (UIWindowScene*)s;
      break;
    }
  }
  if (!scene) {
    wxLogMessage("iOS: no window scene for the welcome message");
    return false;
  }

  // A window of its own, above the Qt windows and the startup indicator
  // (startup_busy.mm).
  UIWindow* window = [[UIWindow alloc] initWithWindowScene:scene];
  window.windowLevel = UIWindowLevelAlert + 2;
  window.rootViewController = [[[UIViewController alloc] init] autorelease];
  window.hidden = NO;

  UIAlertController* alert = [UIAlertController
      alertControllerWithTitle:ToNSString(title)
                       message:ToNSString(Paragraphs(message))
                preferredStyle:UIAlertControllerStyleAlert];
  QEventLoop loop;
  QEventLoop* loop_ptr = &loop;
  __block bool agreed = false;
  [alert addAction:[UIAlertAction actionWithTitle:ToNSString(_("Cancel"))
                                            style:UIAlertActionStyleCancel
                                          handler:^(UIAlertAction*) {
                                            loop_ptr->quit();
                                          }]];
  UIAlertAction* agree =
      [UIAlertAction actionWithTitle:ToNSString(_("Agree"))
                               style:UIAlertActionStyleDefault
                             handler:^(UIAlertAction*) {
                               agreed = true;
                               loop_ptr->quit();
                             }];
  [alert addAction:agree];
  alert.preferredAction = agree;
  [window.rootViewController presentViewController:alert
                                          animated:YES
                                        completion:nil];
  loop.exec();

  window.hidden = YES;
  [window release];
  return agreed;
}
