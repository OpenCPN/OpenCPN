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
 * iOS: the position of the device as NMEA 0183 for the "Internal GPS"
 * connection.
 *
 * The core uses the Android driver (CommDriverN0183AndroidInt) for it, which
 * calls androidStartGPS() and androidStopGPS(). On iOS these start and stop
 * Core Location, and each location update goes to the driver as $GPRMC and
 * $GPGGA sentences.
 */

#import <CoreLocation/CoreLocation.h>
#import <Foundation/Foundation.h>

#include <cmath>
#include <cstdio>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

#include <wx/app.h>
#include <wx/event.h>
#include <wx/intl.h>
#include <wx/log.h>
#include <wx/string.h>

#include "model/comm_drv_n0183_android_int.h"
#include "gui_lib.h"

#if __has_feature(objc_arc)
#error "internal_gps.mm uses manual reference counting"
#endif

static wxEvtHandler* s_consumer = nullptr;

static void SendSentence(const std::string& body) {
  if (!s_consumer) return;
  unsigned char checksum = 0;
  for (char c : body) checksum ^= static_cast<unsigned char>(c);
  char tail[8];
  snprintf(tail, sizeof(tail), "*%02X\r\n", checksum);
  const std::string sentence = "$" + body + tail;
  auto payload = std::make_shared<std::vector<unsigned char>>(sentence.begin(),
                                                              sentence.end());
  CommDriverN0183AndroidIntEvent ev(wxEVT_COMMDRIVER_N0183_ANDROID_INT, 0);
  ev.SetPayload(payload);
  s_consumer->AddPendingEvent(ev);
}

static wxString ToWx(NSString* s) {
  return s ? wxString::FromUTF8(s.UTF8String) : wxString();
}

static std::string LatLon(double deg, bool lat) {
  const char hemisphere =
      lat ? (deg >= 0 ? 'N' : 'S') : (deg >= 0 ? 'E' : 'W');
  // Round to 1/10000 minute before splitting, so the minutes never read 60.
  const long long units = std::llround(std::fabs(deg) * 600000.0);
  const int d = static_cast<int>(units / 600000);
  const double m = (units % 600000) / 10000.0;
  char buf[32];
  snprintf(buf, sizeof(buf), lat ? "%02d%07.4f,%c" : "%03d%07.4f,%c", d, m,
           hemisphere);
  return buf;
}

// A fix is sent again every second while it is no older than this. Core
// Location may send no new location while the device does not move, and the
// GPS watchdog of OpenCPN then reports the fix lost after 10 s.
static constexpr double kMaxRepeatAge = 30.0;  // s

static CFAbsoluteTime s_lastSent = 0;  // when the last fix was sent

static void SendFix(CLLocation* loc) {
  s_lastSent = CFAbsoluteTimeGetCurrent();
  // Round to 1/100 s before splitting, so the seconds never read 60.
  const long long centis =
      std::llround(loc.timestamp.timeIntervalSince1970 * 100.0);
  const time_t t = static_cast<time_t>(centis / 100);
  struct tm utc;
  gmtime_r(&t, &utc);
  char hms[16], dmy[8];
  snprintf(hms, sizeof(hms), "%02d%02d%02d.%02d", utc.tm_hour, utc.tm_min,
           utc.tm_sec, static_cast<int>(centis % 100));
  snprintf(dmy, sizeof(dmy), "%02d%02d%02d", utc.tm_mday, utc.tm_mon + 1,
           utc.tm_year % 100);

  const std::string pos = LatLon(loc.coordinate.latitude, true) + "," +
                          LatLon(loc.coordinate.longitude, false);
  char sog[16] = "", cog[16] = "";
  if (loc.speed >= 0)
    snprintf(sog, sizeof(sog), "%.1f", loc.speed * 3600.0 / 1852.0);
  if (loc.course >= 0) snprintf(cog, sizeof(cog), "%.1f", loc.course);
  SendSentence(std::string("GPRMC,") + hms + ",A," + pos + "," + sog + "," +
               cog + "," + dmy + ",,,A");

  // iOS gives no number of satellites; the HDOP is estimated as the
  // horizontal accuracy / 5 m. No altitude without a valid vertical accuracy.
  char alt[16] = "";
  if (loc.verticalAccuracy >= 0)
    snprintf(alt, sizeof(alt), "%.1f", loc.altitude);
  char rest[64];
  snprintf(rest, sizeof(rest), ",1,,%.1f,%s,M,,M,,",
           loc.horizontalAccuracy / 5.0, alt);
  SendSentence(std::string("GPGGA,") + hms + "," + pos + rest);
}

@interface OcpnIosGps : NSObject <CLLocationManagerDelegate>
@property(nonatomic, retain) CLLocationManager* manager;
@property(nonatomic, retain) CLLocation* last;
@property(nonatomic, assign) NSTimer* repeatTimer;
@property(nonatomic, assign) BOOL deniedReported;
@end

@implementation OcpnIosGps
- (instancetype)init {
  if ((self = [super init])) {
    CLLocationManager* manager = [[[CLLocationManager alloc] init] autorelease];
    manager.delegate = self;
    manager.desiredAccuracy = kCLLocationAccuracyBest;
    manager.distanceFilter = kCLDistanceFilterNone;
    manager.activityType = CLActivityTypeOtherNavigation;
    self.manager = manager;
  }
  return self;
}
- (void)dealloc {
  [self.repeatTimer invalidate];
  self.manager.delegate = nil;
  [self.manager stopUpdatingLocation];
  self.manager = nil;
  self.last = nil;
  [super dealloc];
}
- (void)start {
  if (self.manager.authorizationStatus == kCLAuthorizationStatusNotDetermined)
    [self.manager requestWhenInUseAuthorization];
  [self.manager startUpdatingLocation];
  if (!self.repeatTimer) {
    // The run loop retains the timer, and the timer its target: the timer is
    // invalidated in -stop.
    self.repeatTimer =
        [NSTimer scheduledTimerWithTimeInterval:1.0
                                         target:self
                                       selector:@selector(repeatFix:)
                                       userInfo:nil
                                        repeats:YES];
  }
}
- (void)stop {
  [self.repeatTimer invalidate];
  self.repeatTimer = nil;
}
- (void)repeatFix:(NSTimer*)timer {
  // Only when Core Location sent nothing in the last second.
  if (CFAbsoluteTimeGetCurrent() - s_lastSent < 1.5) return;
  if (self.last &&
      -self.last.timestamp.timeIntervalSinceNow <= kMaxRepeatAge)
    SendFix(self.last);
}
- (void)locationManager:(CLLocationManager*)manager
     didUpdateLocations:(NSArray<CLLocation*>*)locations {
  CLLocation* loc = locations.lastObject;
  if (!loc || loc.horizontalAccuracy < 0) return;
  // Core Location first reports the last known location, which can be old.
  if (-loc.timestamp.timeIntervalSinceNow > 10.0) return;
  self.last = loc;
  SendFix(loc);
}
- (void)locationManagerDidChangeAuthorization:(CLLocationManager*)manager {
  const CLAuthorizationStatus status = manager.authorizationStatus;
  if (status != kCLAuthorizationStatusDenied &&
      status != kCLAuthorizationStatusRestricted) {
    self.deniedReported = NO;
    return;
  }
  if (self.deniedReported) return;
  self.deniedReported = YES;
  wxLogWarning("Internal GPS: no access to the location of the device");
  // Not from inside the Core Location callback.
  if (wxTheApp)
    wxTheApp->CallAfter([]() {
      OCPNMessageBox(nullptr, _("Location access for OpenCPN is off."),
                     _("Internal GPS"), wxOK);
    });
}
- (void)locationManager:(CLLocationManager*)manager
       didFailWithError:(NSError*)error {
  // kCLErrorLocationUnknown is temporary: Core Location keeps trying. A
  // denied access is reported by locationManagerDidChangeAuthorization.
  if (error.code == kCLErrorLocationUnknown || error.code == kCLErrorDenied)
    return;
  wxLogMessage("Internal GPS: %s", ToWx(error.localizedDescription));
}
@end

static OcpnIosGps* s_gps = nil;

bool androidStartGPS(wxEvtHandler* consumer) {
  s_consumer = consumer;
  // Called on the main thread: a CLLocationManager delivers its updates on
  // the run loop of the thread that creates it.
  if (!s_gps) s_gps = [[OcpnIosGps alloc] init];
  [s_gps start];
  return true;
}

bool androidStopGPS() {
  [s_gps stop];
  [s_gps release];
  s_gps = nil;
  s_consumer = nullptr;
  return true;
}
