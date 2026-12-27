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
 * iOS: busy indicators.
 *
 * - At startup a window of its own over the Qt windows, with a spinner and
 *   "Starting OpenCPN...". The spinner is a Core Animation animation, so it
 *   also turns while the main thread is busy loading the chart database and
 *   the plugins.
 * - The busy spinner of AbstractPlatform: a small box in the middle of the
 *   screen. It fades in after a short delay, so short work does not flash it.
 */

#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

#include <QApplication>
#include <QList>
#include <QTimer>
#include <QWidget>

#include <wx/intl.h>
#include <wx/string.h>

#include "model/ios_hooks.h"

#if __has_feature(objc_arc)
#error "startup_busy.mm uses manual reference counting"
#endif

static UIWindowScene* FirstWindowScene() {
  for (UIScene* scene in [UIApplication sharedApplication].connectedScenes)
    if ([scene isKindOfClass:[UIWindowScene class]])
      return (UIWindowScene*)scene;
  return nil;
}

static NSString* ToNSString(const wxString& s) {
  return [NSString stringWithUTF8String:s.utf8_str().data()];
}

static UIWindow* s_startup_window = nil;

static void HideStartupBusy() {
  if (!s_startup_window) return;
  s_startup_window.hidden = YES;
  [s_startup_window release];
  s_startup_window = nil;
}

void ocpnios_ShowStartupBusy() {
  if (s_startup_window) return;
  UIWindowScene* scene = FirstWindowScene();
  if (!scene) return;

  UIWindow* window = [[UIWindow alloc] initWithWindowScene:scene];
  window.windowLevel = UIWindowLevelAlert + 1;
  UIViewController* controller = [[[UIViewController alloc] init] autorelease];
  UIView* root = controller.view;
  root.backgroundColor = [UIColor systemGroupedBackgroundColor];

  UIActivityIndicatorView* spinner = [[[UIActivityIndicatorView alloc]
      initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge]
      autorelease];
  spinner.translatesAutoresizingMaskIntoConstraints = NO;
  [spinner startAnimating];
  [root addSubview:spinner];

  UILabel* label = [[[UILabel alloc] init] autorelease];
  label.text = ToNSString(_("Starting OpenCPN..."));
  label.textColor = [UIColor secondaryLabelColor];
  label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
  // Within the margins, on two lines if needed: with the largest text size
  // the line does not fit a small iPhone.
  label.numberOfLines = 0;
  label.textAlignment = NSTextAlignmentCenter;
  label.translatesAutoresizingMaskIntoConstraints = NO;
  [root addSubview:label];

  UILayoutGuide* margins = root.layoutMarginsGuide;
  [NSLayoutConstraint activateConstraints:@[
    [spinner.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],
    [spinner.centerYAnchor constraintEqualToAnchor:root.centerYAnchor
                                          constant:-16],
    [label.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],
    [label.topAnchor constraintEqualToAnchor:spinner.bottomAnchor constant:16],
    [label.leadingAnchor
        constraintGreaterThanOrEqualToAnchor:margins.leadingAnchor],
    [label.trailingAnchor
        constraintLessThanOrEqualToAnchor:margins.trailingAnchor],
  ]];

  window.rootViewController = controller;
  window.hidden = NO;
  s_startup_window = window;
  // Show it now: the main thread goes on for a while without the run loop.
  [CATransaction flush];
  // Gone once the main loop runs, after MyApp::OnInit().
  QTimer::singleShot(0, [] { HideStartupBusy(); });
}

static UIWindow* s_hud_window = nil;
static const double kHudDelay = 0.5;
static const double kHudFade = 0.2;

static UIWindow* MakeHudWindow() {
  UIWindowScene* scene = FirstWindowScene();
  if (!scene) return nil;

  UIWindow* window = [[UIWindow alloc] initWithWindowScene:scene];
  window.windowLevel = UIWindowLevelAlert + 1;
  window.backgroundColor = [UIColor clearColor];
  window.userInteractionEnabled = NO;
  UIViewController* controller = [[[UIViewController alloc] init] autorelease];
  UIView* root = controller.view;
  root.backgroundColor = [UIColor clearColor];

  UIVisualEffectView* box = [[[UIVisualEffectView alloc]
      initWithEffect:[UIBlurEffect
                         effectWithStyle:UIBlurEffectStyleSystemMaterial]]
      autorelease];
  box.layer.cornerRadius = 14;
  box.layer.masksToBounds = YES;
  box.translatesAutoresizingMaskIntoConstraints = NO;
  [root addSubview:box];

  UIActivityIndicatorView* spinner = [[[UIActivityIndicatorView alloc]
      initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge]
      autorelease];
  spinner.translatesAutoresizingMaskIntoConstraints = NO;
  [spinner startAnimating];
  [box.contentView addSubview:spinner];

  UILabel* label = [[[UILabel alloc] init] autorelease];
  label.text = ToNSString(_("Working..."));
  label.textColor = [UIColor secondaryLabelColor];
  label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
  label.translatesAutoresizingMaskIntoConstraints = NO;
  [box.contentView addSubview:label];

  [NSLayoutConstraint activateConstraints:@[
    [box.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],
    [box.centerYAnchor constraintEqualToAnchor:root.centerYAnchor],
    [box.widthAnchor
        constraintEqualToConstant:MAX(140, ceil(label.intrinsicContentSize
                                                     .width) +
                                               48)],
    [box.heightAnchor constraintEqualToConstant:120],
    [spinner.centerXAnchor constraintEqualToAnchor:box.centerXAnchor],
    [spinner.topAnchor constraintEqualToAnchor:box.topAnchor constant:28],
    [label.centerXAnchor constraintEqualToAnchor:box.centerXAnchor],
    [label.topAnchor constraintEqualToAnchor:spinner.bottomAnchor constant:14],
  ]];
  window.rootViewController = controller;
  return window;
}

void ocpnios_ShowBusyHud() {
  if (s_startup_window) return;
  if (!s_hud_window) s_hud_window = MakeHudWindow();
  if (!s_hud_window || !s_hud_window.hidden) return;

  // The main thread is busy until the work is done, so no timer: Core
  // Animation fades the box in after the delay. If the work is done before,
  // the box goes away before it was visible.
  CALayer* layer = s_hud_window.rootViewController.view.layer;
  layer.opacity = 0;
  CABasicAnimation* fade = [CABasicAnimation animationWithKeyPath:@"opacity"];
  fade.fromValue = @0.0;
  fade.toValue = @1.0;
  fade.beginTime = CACurrentMediaTime() + kHudDelay;
  fade.duration = kHudFade;
  fade.fillMode = kCAFillModeForwards;
  fade.removedOnCompletion = NO;
  [layer addAnimation:fade forKey:@"ocpn_busy"];
  s_hud_window.hidden = NO;
  // Lay out now: the main thread does not get to the normal layout pass.
  [s_hud_window layoutIfNeeded];
  // The flush also displays the Qt layers, and Qt would then paint its windows
  // here, in the middle of the caller's work. WayPointmanGui::ProcessIcons()
  // shows the spinner after deleting the mark icons and before the marks
  // reload them; painting then drew a route with deleted icons. Only the
  // indicator goes on screen; Qt paints again once the work is done.
  QList<QWidget*> paused;
  for (QWidget* w : QApplication::topLevelWidgets())
    if (w->isVisible() && w->updatesEnabled()) {
      w->setUpdatesEnabled(false);
      paused.append(w);
    }
  [CATransaction flush];
  for (QWidget* w : paused) w->setUpdatesEnabled(true);
}

void ocpnios_HideBusyHud() {
  if (!s_hud_window || s_hud_window.hidden) return;
  [s_hud_window.rootViewController.view.layer
      removeAnimationForKey:@"ocpn_busy"];
  s_hud_window.hidden = YES;
}
