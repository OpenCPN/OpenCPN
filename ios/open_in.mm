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
 * iOS: receive the files other apps open in OpenCPN (in Files: a tap on the
 * file, "Open with" or the share sheet). The document types are declared in
 * buildios/Info.plist.in.
 *
 * The URLs arrive at Qt's scene delegate, which hands them to
 * QDesktopServices; that needs a slot made by moc, and OpenCPN is built
 * without moc. So the two methods of the scene delegate that carry the URLs
 * are wrapped here: scene:openURLContexts: (the app runs) and
 * scene:willConnectToSession:options: (the app is started by the share).
 *
 * Each file is copied right away, while the access to it is open, into a
 * folder of its own in the app's temporary folder, off the main thread.
 * open_in.cpp takes it from there once the app has started.
 */

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include <objc/runtime.h>

#include <climits>
#include <cstdlib>
#include <string>

// open_in.cpp, on the main thread; false while the application object does
// not exist yet.
bool IosOpenInQueued(const std::string& staged);

namespace {

NSString* RealPath(NSString* p) {
  char buf[PATH_MAX];
  return p.length && realpath(p.fileSystemRepresentation, buf)
             ? [NSString stringWithUTF8String:buf]
             : p;
}

/** A file that is not opened in place is handed over as a copy in
 * Documents/Inbox; ours is in the staging folder now. */
void RemoveFromInbox(NSURL* url) {
  NSString* inbox = RealPath(
      [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/Inbox"]);
  NSString* real = RealPath(url.path);
  if (!inbox.length || ![real hasPrefix:[inbox stringByAppendingString:@"/"]])
    return;
  NSFileManager* fm = NSFileManager.defaultManager;
  [fm removeItemAtPath:real error:nil];
  NSArray* left = [fm contentsOfDirectoryAtPath:inbox error:nil];
  if (left && left.count == 0) [fm removeItemAtPath:inbox error:nil];
}

/**
 * At a cold start the same URL comes twice: in the connection options, and
 * through Qt's scene:willConnectToSession:options:, which passes it on to
 * scene:openURLContexts:. Once is enough.
 */
bool SeenJustNow(NSURL* url) {
  static NSMutableDictionary<NSString*, NSDate*>* seen =
      [[NSMutableDictionary alloc] init];
  NSDate* last = seen[url.absoluteString];
  seen[url.absoluteString] = [NSDate date];
  return last && -last.timeIntervalSinceNow < 2;
}

void Queue(const std::string& staged) {
  if (IosOpenInQueued(staged)) return;
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 500 * NSEC_PER_MSEC),
                 dispatch_get_main_queue(), ^{
                   Queue(staged);
                 });
}

/** A chart file already in a folder in Documents/Charts (Files: On My iPhone >
 * OpenCPN > Charts). */
bool InOwnCharts(NSURL* url) {
  NSString* charts = RealPath(
      [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/Charts"]);
  NSString* ext = url.pathExtension.lowercaseString;
  return charts.length &&
         ([ext isEqualToString:@"kap"] || [ext isEqualToString:@"mbtiles"]) &&
         [RealPath(url.path).stringByDeletingLastPathComponent
             hasPrefix:[charts stringByAppendingString:@"/"]];
}

void Fetch(NSURL* url, bool in_place) {
  if (in_place && InOwnCharts(url)) {
    // Used where it is: a copy would add the chart a second time.
    const std::string path(RealPath(url.path).fileSystemRepresentation);
    dispatch_async(dispatch_get_main_queue(), ^{
      Queue(path);
    });
    return;
  }
  const BOOL access = [url startAccessingSecurityScopedResource];
  NSFileManager* fm = NSFileManager.defaultManager;
  NSString* dir = [NSTemporaryDirectory()
      stringByAppendingPathComponent:
          [NSString stringWithFormat:@"ocpn-open-in/%@",
                                     NSUUID.UUID.UUIDString]];
  [fm createDirectoryAtPath:dir
      withIntermediateDirectories:YES
                       attributes:nil
                            error:nil];
  NSString* name =
      url.lastPathComponent.length ? url.lastPathComponent : @"file";
  NSString* dest = [dir stringByAppendingPathComponent:name];
  // Under manual reference counting __block does not retain.
  __block BOOL copied = NO;
  __block NSError* copy_err = nil;
  void (^accessor)(NSURL*) = ^(NSURL* read_url) {
    NSError* e = nil;
    copied = [fm copyItemAtURL:read_url
                         toURL:[NSURL fileURLWithPath:dest]
                         error:&e];
    if (!copied) copy_err = [e retain];
  };
  NSError* err = nil;
  NSFileCoordinator* fc = [[NSFileCoordinator alloc] initWithFilePresenter:nil];
  [fc coordinateReadingItemAtURL:url
                         options:NSFileCoordinatorReadingWithoutChanges
                           error:&err
                      byAccessor:accessor];
  [fc release];
  if (access) [url stopAccessingSecurityScopedResource];
  if (copied && !in_place) RemoveFromInbox(url);
  NSLog(@"OpenCPN open-in: %@ %@ %@", url.path,
        copied ? @"copied" : @"not copied",
        copy_err ? copy_err.localizedDescription
                 : (err ? err.localizedDescription : @""));
  [copy_err release];
  if (!copied) {
    [fm removeItemAtPath:dir error:nil];
    return;
  }
  const std::string staged(dest.fileSystemRepresentation);
  dispatch_async(dispatch_get_main_queue(), ^{
    Queue(staged);
  });
}

/** The copy runs off the main thread: a large file, or one iCloud still has
 * to download, would hold up the interface. */
void Receive(UIOpenURLContext* context) {
  NSURL* url = context.URL;
  if (!url.isFileURL || SeenJustNow(url)) return;
  const bool in_place = context.options.openInPlace;
  // The block is copied by dispatch_async and retains url.
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    @autoreleasepool {
      Fetch(url, in_place);
    }
  });
}

void ReceiveAll(NSSet<UIOpenURLContext*>* contexts) {
  for (UIOpenURLContext* c in contexts) Receive(c);
}

/** URLs that are not files go to Qt as before. */
NSSet<UIOpenURLContext*>* NotFiles(NSSet<UIOpenURLContext*>* contexts) {
  NSMutableSet* rest = [NSMutableSet set];
  for (UIOpenURLContext* c in contexts)
    if (!c.URL.isFileURL) [rest addObject:c];
  return rest;
}

IMP s_open_urls = nullptr;
IMP s_will_connect = nullptr;

void OpenUrlContexts(id self, SEL sel, UIScene* scene,
                     NSSet<UIOpenURLContext*>* contexts) {
  ReceiveAll(contexts);
  NSSet* rest = NotFiles(contexts);
  if (rest.count && s_open_urls)
    ((void (*)(id, SEL, UIScene*, NSSet*))s_open_urls)(self, sel, scene, rest);
  else if (rest.count)
    NSLog(@"OpenCPN open-in: %lu URLs dropped", (unsigned long)rest.count);
}

void WillConnect(id self, SEL sel, UIScene* scene, UISceneSession* session,
                 UISceneConnectionOptions* options) {
  if (s_will_connect)
    ((void (*)(id, SEL, UIScene*, UISceneSession*,
               UISceneConnectionOptions*))s_will_connect)(self, sel, scene,
                                                          session, options);
  // After Qt has set up its window: the files the app was started with.
  if (options.URLContexts.count) ReceiveAll(options.URLContexts);
}

}  // namespace

/** Qt registers its scene delegate class when the app loads. Written against
 * Qt 6.12, where both methods exist. */
@interface OcpnOpenIn : NSObject
@end

@implementation OcpnOpenIn
+ (void)load {
  Class cls = NSClassFromString(@"QIOSWindowSceneDelegate");
  if (!cls) {
    NSLog(@"OpenCPN open-in: QIOSWindowSceneDelegate not found");
    return;
  }
  SEL open = @selector(scene:openURLContexts:);
  if (Method m = class_getInstanceMethod(cls, open))
    s_open_urls = method_setImplementation(m, (IMP)OpenUrlContexts);
  else
    class_addMethod(cls, open, (IMP)OpenUrlContexts, "v@:@@");
  SEL connect = @selector(scene:willConnectToSession:options:);
  if (Method m = class_getInstanceMethod(cls, connect))
    s_will_connect = method_setImplementation(m, (IMP)WillConnect);
  else
    class_addMethod(cls, connect, (IMP)WillConnect, "v@:@@@");
}
@end
