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
 * iOS: sound through AVFoundation. wxSound does not work under wxQt on iOS;
 * o_sound::Factory() uses this class there.
 *
 * The audio session uses the Playback category, so an alarm also sounds with
 * the silent switch on, and mixes with the audio of other apps.
 */

#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>

#include <unistd.h>

#include <string>

#include <wx/log.h>
#include <wx/string.h>

#include "o_sound/sound.h"

#if __has_feature(objc_arc)
#error "ios_sound.mm uses manual reference counting"
#endif

class IosSound;

static wxString ToWx(NSString* s) {
  return s ? wxString::FromUTF8(s.UTF8String) : wxString();
}

@interface OcpnIosSoundDelegate : NSObject <AVAudioPlayerDelegate>
@property(nonatomic, assign) IosSound* owner;
@end

class IosSound : public o_sound::Sound {
public:
  IosSound() = default;
  ~IosSound() override { Release(); }

  std::string GetDeviceInfo(int) override { return "iOS AVAudioPlayer"; }

  bool Load(const char* path, int deviceIx) override {
    Release();
    m_ok = false;
    if (!path || !*path) return false;
    NSString* file = ResolvePath([NSString stringWithUTF8String:path]);
    if (!file) return false;
    PrepareSession();
    NSError* err = nil;
    AVAudioPlayer* player =
        [[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:file]
                                               error:&err];
    if (!player) {
      wxLogWarning("iOS: cannot load sound %s: %s", ToWx(file),
                   ToWx(err.localizedDescription));
      return false;
    }
    m_delegate = (void*)[[OcpnIosSoundDelegate alloc] init];
    ((OcpnIosSoundDelegate*)m_delegate).owner = this;
    player.delegate = (OcpnIosSoundDelegate*)m_delegate;
    [player prepareToPlay];
    m_player = (void*)player;
    m_soundfile = file.UTF8String;
    m_ok = true;
    return true;
  }

  void UnLoad() override { Release(); }

  bool Play() override {
    if (!m_ok || !m_player) return false;
    AVAudioPlayer* player = (AVAudioPlayer*)m_player;
    if (player.playing) return false;
    if (![player play]) return false;
    if (m_on_finished) return true;  // The delegate reports the end
    // Synchronous: wait until the sound is done; the audio runs on a thread of
    // its own.
    const NSTimeInterval limit = player.duration + 1.0;
    NSDate* start = [NSDate date];
    while (player.playing && -[start timeIntervalSinceNow] < limit)
      usleep(20000);
    return true;
  }

  bool Stop() override {
    bool was_playing = false;
    if (m_player) {
      AVAudioPlayer* player = (AVAudioPlayer*)m_player;
      was_playing = player.playing;
      [player stop];
    }
    m_ok = false;
    // AVAudioPlayer does not report a stopped sound to the delegate. Report it
    // here, as the other o_sound backends do when a sound is stopped.
    if (was_playing) Finished();  // May delete this object
    return true;
  }

  void Finished() {
    if (m_on_finished) {
      auto callback = m_on_finished;
      m_on_finished = nullptr;
      callback(m_callback_data);  // May delete this object
    }
  }

private:
  void Release() {
    if (m_player) {
      AVAudioPlayer* player = (AVAudioPlayer*)m_player;
      player.delegate = nil;
      [player stop];
      CFRelease(m_player);
      m_player = nullptr;
    }
    if (m_delegate) {
      ((OcpnIosSoundDelegate*)m_delegate).owner = nullptr;
      CFRelease(m_delegate);
      m_delegate = nullptr;
    }
  }

  // The config keeps an absolute path into the app bundle, and that path
  // changes with every installation. If the file is not there, look for the
  // part after ".app/" in the current bundle.
  static NSString* ResolvePath(NSString* path) {
    NSFileManager* fm = [NSFileManager defaultManager];
    if ([fm fileExistsAtPath:path]) return path;
    NSRange r = [path rangeOfString:@".app/" options:NSBackwardsSearch];
    if (r.location != NSNotFound) {
      NSString* rel = [path substringFromIndex:r.location + r.length];
      NSString* moved =
          [[NSBundle mainBundle].bundlePath stringByAppendingPathComponent:rel];
      if ([fm fileExistsAtPath:moved]) return moved;
    }
    wxLogWarning("iOS: sound file not found: %s", ToWx(path));
    return nil;
  }

  static void PrepareSession() {
    static bool done = false;
    if (done) return;
    AVAudioSession* session = [AVAudioSession sharedInstance];
    NSError* err = nil;
    if (![session setCategory:AVAudioSessionCategoryPlayback
                  withOptions:AVAudioSessionCategoryOptionMixWithOthers
                        error:&err] ||
        ![session setActive:YES error:&err]) {
      wxLogWarning("iOS: audio session: %s", ToWx(err.localizedDescription));
      return;  // Try again with the next sound
    }
    done = true;
  }

  // Objective-C objects as CF references (manual reference counting)
  void* m_player = nullptr;
  void* m_delegate = nullptr;
};

@implementation OcpnIosSoundDelegate
// The finished callback may delete the IosSound, which releases the player
// and this delegate: keep both until the callback has returned. The callback
// always runs on the main thread.
- (void)reportFinished:(AVAudioPlayer*)player {
  [[player retain] autorelease];
  [[self retain] autorelease];
  if (![NSThread isMainThread]) {
    dispatch_async(dispatch_get_main_queue(), ^{
      [self reportFinished:player];
    });
    return;
  }
  if (self.owner) self.owner->Finished();
}
- (void)audioPlayerDidFinishPlaying:(AVAudioPlayer*)player
                       successfully:(BOOL)flag {
  [self reportFinished:player];
}
- (void)audioPlayerDecodeErrorDidOccur:(AVAudioPlayer*)player
                                 error:(NSError*)error {
  [self reportFinished:player];
}
@end

o_sound::Sound* ocpnios_NewSound() { return new IosSound(); }
