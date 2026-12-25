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
 * iOS: the share sheet (UIActivityViewController) for a file.
 */

#import <UIKit/UIKit.h>

#include "model/ios_hooks.h"

#if __has_feature(objc_arc)
#error "share_sheet.mm uses manual reference counting"
#endif

static UIViewController* TopViewController() {
  UIWindow* key = nil;
  for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:[UIWindowScene class]]) continue;
    for (UIWindow* w in ((UIWindowScene*)scene).windows) {
      if (w.isKeyWindow) {
        key = w;
        break;
      }
    }
    if (key) break;
  }
  UIViewController* vc = key.rootViewController;
  while (vc.presentedViewController) vc = vc.presentedViewController;
  return vc;
}

void IosShareFile(const char* path) {
  if (!path || !*path) return;
  NSString* p = [NSString stringWithUTF8String:path];
  if (![[NSFileManager defaultManager] fileExistsAtPath:p]) return;
  NSURL* url = [NSURL fileURLWithPath:p];
  // After the current event, so that the caller has finished.
  dispatch_async(dispatch_get_main_queue(), ^{
    UIViewController* top = TopViewController();
    if (!top) return;
    UIActivityViewController* avc =
        [[UIActivityViewController alloc] initWithActivityItems:@[ url ]
                                          applicationActivities:nil];
    // On an iPad the share sheet is a popover, which needs an anchor.
    UIPopoverPresentationController* pop = avc.popoverPresentationController;
    if (pop) {
      pop.sourceView = top.view;
      pop.sourceRect = CGRectMake(CGRectGetMidX(top.view.bounds),
                                  CGRectGetMidY(top.view.bounds), 1, 1);
      pop.permittedArrowDirections = 0;
    }
    [top presentViewController:avc animated:YES completion:nil];
    [avc release];
  });
}
