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
 * iOS: the system document picker for wxFileDialog (open) and wxDirDialog.
 *
 * buildios/wxWidgets-3.3.4-ios.patch declares ocpnios_pick_open_file() and
 * ocpnios_pick_folder() as weak functions and calls them from ShowModal().
 * Without them wxQt uses the Qt file dialog, which does not appear on iOS.
 *
 * A file outside the app (iCloud Drive, another app) is copied into the
 * folder the dialog asked for, or into Documents, because the access the
 * picker gives ends when the app quits. A folder outside the app is used
 * where it is; it gets a security-scoped bookmark, which is opened again at
 * the next start, so that charts in that folder stay readable.
 */

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <climits>
#include <cstdlib>

#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QString>

#include <wx/log.h>

@interface OcpnDocumentPickerDelegate : NSObject <UIDocumentPickerDelegate>
@property(nonatomic, assign) BOOL done;
@property(nonatomic, retain) NSURL* picked;
@end

@implementation OcpnDocumentPickerDelegate
- (void)documentPicker:(UIDocumentPickerViewController*)controller
    didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
  self.picked = urls.firstObject;
  self.done = YES;
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController*)controller {
  self.picked = nil;
  self.done = YES;
}
- (void)dealloc {
  [_picked release];
  [super dealloc];
}
@end

namespace {

/** Key in the user defaults: a dictionary from folder path to bookmark. */
NSString* const kFolderBookmarks = @"ocpniosFolderBookmarks";

/**
 * The view controller to present on: the top one of the main window. Not the
 * keyboard window, which can be the key window; a picker presented there
 * does not appear.
 */
UIViewController* TopController() {
  UIWindow* main = nil;
  for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:[UIWindowScene class]]) continue;
    for (UIWindow* w in ((UIWindowScene*)scene).windows) {
      if (w.windowLevel != UIWindowLevelNormal || !w.rootViewController)
        continue;
      if ([NSStringFromClass([w class]) hasPrefix:@"UITextEffects"]) continue;
      if (!main || w.isKeyWindow) main = w;
    }
  }
  UIViewController* vc = main.rootViewController;
  while (vc.presentedViewController &&
         !vc.presentedViewController.isBeingDismissed)
    vc = vc.presentedViewController;
  return vc;
}

/**
 * The path with symbolic links resolved. On a device the picker gives
 * /private/var/mobile/... while NSHomeDirectory() is /var/mobile/...
 */
NSString* RealPath(NSString* path) {
  char buf[PATH_MAX];
  return path.length && realpath(path.fileSystemRepresentation, buf)
             ? [NSString stringWithUTF8String:buf]
             : path;
}

bool IsInsideApp(NSString* path) {
  NSString* home = [RealPath(NSHomeDirectory()) stringByAppendingString:@"/"];
  return [RealPath(path) hasPrefix:home];
}

/** "dir/name.ext", or "dir/name (n).ext" for n >= 2. */
NSString* NumberedName(NSString* dir, NSString* name, int n) {
  if (n < 2) return [dir stringByAppendingPathComponent:name];
  NSString* numbered = [NSString
      stringWithFormat:@"%@ (%d)", name.stringByDeletingPathExtension, n];
  if (name.pathExtension.length)
    numbered = [numbered stringByAppendingPathExtension:name.pathExtension];
  return [dir stringByAppendingPathComponent:numbered];
}

void SaveBookmark(NSString* path, NSData* bookmark) {
  NSUserDefaults* defaults = NSUserDefaults.standardUserDefaults;
  NSMutableDictionary* all = [NSMutableDictionary
      dictionaryWithDictionary:[defaults dictionaryForKey:kFolderBookmarks]
                                   ?: @{}];
  if (bookmark)
    all[path] = bookmark;
  else
    [all removeObjectForKey:path];
  [defaults setObject:all forKey:kFolderBookmarks];
}

/**
 * Keep the access to a picked folder outside the app, as in Apple's
 * "Providing access to directories": a minimal bookmark, made while the
 * security-scoped access is open. The access stays open while the app runs,
 * because the chart database reads the folder later. The bookmark is kept
 * until it can no longer be resolved; removing the folder from the chart
 * folders does not remove it.
 */
void KeepFolderAccess(NSURL* url) {
  NSError* err = nil;
  NSData* bookmark =
      [url bookmarkDataWithOptions:NSURLBookmarkCreationMinimalBookmark
          includingResourceValuesForKeys:nil
                           relativeToURL:nil
                                   error:&err];
  if (!bookmark) {
    wxLogMessage("Document picker: no bookmark for %s: %s",
                 [url.path UTF8String],
                 [err.localizedDescription UTF8String]);
    return;
  }
  SaveBookmark(RealPath(url.path), bookmark);
  wxLogMessage("Document picker: bookmark saved for %s", [url.path UTF8String]);
}

/**
 * At start, before the chart database is read: open the folders picked
 * earlier again. Runs before the OpenCPN log is open, so it writes to the
 * system log.
 */
void RestoreFolderAccess() {
  NSDictionary* all = [NSUserDefaults.standardUserDefaults
      dictionaryForKey:kFolderBookmarks];
  for (NSString* path in all) {
    NSData* bookmark = all[path];
    if (![bookmark isKindOfClass:[NSData class]]) continue;
    BOOL stale = NO;
    NSError* err = nil;
    NSURL* url = [NSURL URLByResolvingBookmarkData:bookmark
                                           options:0
                                     relativeToURL:nil
                               bookmarkDataIsStale:&stale
                                             error:&err];
    if (!url) {
      NSLog(@"OpenCPN document picker: bookmark for %@ dropped, cannot be "
            @"resolved: %@",
            path, err.localizedDescription);
      SaveBookmark(path, nil);
      continue;
    }
    if (![url startAccessingSecurityScopedResource]) {
      NSLog(@"OpenCPN document picker: no access to %@ (bookmark for %@ "
            @"kept)",
            url.path, path);
      continue;
    }
    if (stale) {
      // Make a new bookmark from the resolved URL, while the access is open.
      // It is stored under the folder's current path; a chart folder that
      // moved has to be added again in OpenCPN.
      NSData* fresh =
          [url bookmarkDataWithOptions:NSURLBookmarkCreationMinimalBookmark
              includingResourceValuesForKeys:nil
                               relativeToURL:nil
                                       error:&err];
      NSLog(@"OpenCPN document picker: stale bookmark for %@ (now %@): %@",
            path, url.path,
            fresh ? @"renewed" : err.localizedDescription);
      if (fresh) {
        SaveBookmark(path, nil);
        SaveBookmark(RealPath(url.path), fresh);
      }
    }
    NSLog(@"OpenCPN document picker: access to %@ open", url.path);
  }
}

/**
 * Copy a picked file outside the app into dir (or Documents if dir is not
 * a writable folder inside the app). An existing file with the same
 * contents is used as it is; nothing in the folder is replaced, a copy that
 * would clash gets the name "name (2).ext". Returns the path to use, or nil.
 */
NSString* CopyIntoApp(NSURL* url, const QString& dir) {
  NSFileManager* fm = NSFileManager.defaultManager;
  NSString* destDir = RealPath(dir.toNSString());
  BOOL isDir = NO;
  if (!destDir.length || !IsInsideApp(destDir) ||
      ![fm fileExistsAtPath:destDir isDirectory:&isDir] || !isDir ||
      ![fm isWritableFileAtPath:destDir])
    destDir = RealPath(
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
            .toNSString());
  NSString* name = url.path.lastPathComponent;

  // Under manual reference counting __block does not retain: what the
  // accessor finds is retained here and released after the log line.
  __block NSString* dest = nil;
  __block BOOL ok = NO;
  __block BOOL coordinated = NO;
  __block NSError* copyErr = nil;
  void (^accessor)(NSURL*) = ^(NSURL* readURL) {
    coordinated = YES;
    for (int n = 1; n < 1000 && !dest; n++) {
      NSString* c = NumberedName(destDir, name, n);
      BOOL cDir = NO;
      if (![fm fileExistsAtPath:c isDirectory:&cDir]) {
        dest = [c retain];
      } else if (!cDir && [fm contentsEqualAtPath:readURL.path andPath:c]) {
        dest = [c retain];
        ok = YES;  // the same file is there already
      }
    }
    if (!dest || ok) return;
    // Copy under a temporary name first, so that a copy that is cut short
    // never has the file's name.
    NSString* tmpName =
        [NSString stringWithFormat:@".ocpn-%@", NSUUID.UUID.UUIDString];
    NSString* tmpPath = [destDir stringByAppendingPathComponent:tmpName];
    NSURL* tmp = [NSURL fileURLWithPath:tmpPath];
    NSError* e = nil;
    ok = [fm copyItemAtURL:readURL toURL:tmp error:&e] &&
         [fm moveItemAtURL:tmp toURL:[NSURL fileURLWithPath:dest] error:&e];
    if (!ok) {
      [fm removeItemAtURL:tmp error:nil];
      copyErr = [e retain];
    }
  };
  NSError* err = nil;
  NSFileCoordinator* fc = [[NSFileCoordinator alloc] initWithFilePresenter:nil];
  [fc coordinateReadingItemAtURL:url
                         options:NSFileCoordinatorReadingWithoutChanges
                           error:&err
                      byAccessor:accessor];
  [fc release];
  const char* where = dest          ? [dest UTF8String]
                      : coordinated ? "(no free name)"
                                    : "(not coordinated)";
  wxLogMessage("Document picker: %s copied to %s: %s %s", [url.path UTF8String],
               where, ok ? "yes" : "no",
               copyErr ? [copyErr.localizedDescription UTF8String]
                       : (err ? [err.localizedDescription UTF8String] : ""));
  [copyErr release];
  [dest autorelease];
  return ok ? dest : nil;
}

/** Handle the URL the picker gave; *out gets the path for the caller. */
bool Picked(NSURL* url, const QString& dir, QString* out, bool folder) {
  if (IsInsideApp(url.path)) {
    // The app's own folders (On My iPhone > OpenCPN): used where they are.
    *out = QString::fromNSString(url.path);
    return !out->isEmpty();
  }
  if (![url startAccessingSecurityScopedResource]) {
    wxLogMessage("Document picker: no access to %s", [url.path UTF8String]);
    return false;
  }
  if (folder) {
    KeepFolderAccess(url);
    *out = QString::fromNSString(url.path);
    return !out->isEmpty();
  }
  NSString* copy = CopyIntoApp(url, dir);
  if (copy) {
    [url stopAccessingSecurityScopedResource];
    *out = QString::fromNSString(copy);
  } else {
    // Not copied: the caller reads the original, so the access stays open.
    *out = QString::fromNSString(url.path);
  }
  return !out->isEmpty();
}

bool Pick(const QString& title, const QString& dir, QString* out,
          bool folder) {
  UIViewController* top = TopController();
  if (!top || !out) return false;

  UIDocumentPickerViewController* picker =
      [[UIDocumentPickerViewController alloc]
          initForOpeningContentTypes:@[ folder ? UTTypeFolder : UTTypeItem ]
                              asCopy:NO];
  picker.allowsMultipleSelection = NO;
  QString start = dir;
  if (start.isEmpty() || !QDir(start).exists())
    start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  if (!start.isEmpty())
    picker.directoryURL = [NSURL fileURLWithPath:start.toNSString()];
  if (!title.isEmpty()) picker.title = title.toNSString();
  OcpnDocumentPickerDelegate* delegate =
      [[OcpnDocumentPickerDelegate alloc] init];
  picker.delegate = delegate;

  // The picker is a remote view and needs the iOS main queue to come up, so
  // wait in the iOS run loop rather than in a QEventLoop (in which the picker
  // never appeared); Qt events are handled in it too. First let a sheet that
  // is going away finish, for at most 2 s.
  NSDate* settle = [NSDate dateWithTimeIntervalSinceNow:2.0];
  while (top.presentedViewController && [settle timeIntervalSinceNow] > 0) {
    @autoreleasepool {
      CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
    }
    top = TopController();
  }
  // Present once: presenting again while the picker is on its way makes
  // UIKit drop it. If it is not up after 10 s, give up.
  [top presentViewController:picker animated:YES completion:nil];
  NSDate* giveUp = [NSDate dateWithTimeIntervalSinceNow:10.0];
  while (!delegate.done) {
    @autoreleasepool {
      CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
    }
    if (!picker.presentingViewController && [giveUp timeIntervalSinceNow] < 0)
      break;
  }

  const bool ok =
      delegate.picked ? Picked(delegate.picked, dir, out, folder) : false;
  picker.delegate = nil;
  [picker release];
  [delegate release];
  return ok;
}

}  // namespace

Q_COREAPP_STARTUP_FUNCTION(RestoreFolderAccess)

// Declared weak in buildios/wxWidgets-3.3.4-ios.patch; keep the signatures.
bool ocpnios_pick_open_file(const QString& title, const QString& dir,
                            QString* out);
bool ocpnios_pick_folder(const QString& title, const QString& dir,
                         QString* out);

bool ocpnios_pick_open_file(const QString& title, const QString& dir,
                            QString* out) {
  return Pick(title, dir, out, false);
}

bool ocpnios_pick_folder(const QString& title, const QString& dir,
                         QString* out) {
  return Pick(title, dir, out, true);
}
