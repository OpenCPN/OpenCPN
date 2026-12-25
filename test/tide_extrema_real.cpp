// SPDX-License-Identifier: GPL-2.0-or-later
// Real harmonic-data regression; see check_real_tide_cache.py.
#include <wx/init.h>
#include <wx/window.h>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cassert>
#include "tcmgr.h"
int OCPNMessageBox(wxWindow*, const wxString&, const wxString&, int, int, int,
                   int) {
  std::abort();
}
struct TideExtrema {
  float high, low;
  time_t highTime, lowTime;
};
// Same query times, step directions and flow decisions as
// ChartCanvas::DrawAllTidesInBBox.
TideExtrema ChartExtrema(TCMgr& mgr, int station, time_t now) {
  float level, val;
  bool rising;
  time_t at;
  TideExtrema r{};
  assert(mgr.GetTideFlowSens(now, -600, station, level, val, rising));
  mgr.GetHightOrLowTide(now - 600, 600, 60, val, rising, station, val, at);
  if (rising) {
    r.high = val;
    r.highTime = at;
  } else {
    r.low = val;
    r.lowTime = at;
  }
  rising = !rising;
  int step = at > now ? -600 : 600;
  mgr.GetHightOrLowTide(now, step, step / 10, level, rising, station, val, at);
  if (rising) {
    r.high = val;
    r.highTime = at;
  } else {
    r.low = val;
    r.lowTime = at;
  }
  return r;
}

int main(int argc, char** argv) {
  assert(argc == 2);
  wxInitializer init;
  assert(init.IsOk());
  std::vector<std::string> sources{argv[1]};
  constexpr time_t when = 1794826800;
  for (bool highFirst : {true, false}) {
    TCMgr sequential;
    sequential.LoadDataSources(sources);
    int station =
        sequential.GetStationIDXbyNameType("Portsmouth", 50.8, -1.1, 'T');
    assert(station > 0);
    for (bool high : {highFirst, !highFirst}) {
      float now = 0, previous = 0;
      bool rising;
      assert(sequential.GetTideFlowSens(when, -600, station, now, previous,
                                        rising));
      TCMgr fresh;
      fresh.LoadDataSources(sources);
      int freshStation =
          fresh.GetStationIDXbyNameType("Portsmouth", 50.8, -1.1, 'T');
      assert(freshStation > 0);
      float expected = 0, actual = 0;
      time_t expectedTime = 0, actualTime = 0;
      fresh.GetHightOrLowTide(when, high ? 600 : -600, high ? 60 : -60, now,
                              high, freshStation, expected, expectedTime);
      sequential.GetHightOrLowTide(when, high ? 600 : -600, high ? 60 : -60,
                                   now, high, station, actual, actualTime);
      printf("%s-first, %s: sequential %.6f @ %ld, fresh %.6f @ %ld\n",
             highFirst ? "high" : "low", high ? "high" : "low", actual,
             (long)actualTime, expected, (long)expectedTime);
      fflush(stdout);
      assert(std::isfinite(actual));
      assert(std::abs(expected - actual) < 0.00001 &&
             expectedTime == actualTime);
    }
  }

  TCMgr shared;
  shared.LoadDataSources(sources);
  int station = shared.GetStationIDXbyNameType("Portsmouth", 50.8, -1.1, 'T');
  assert(station > 0);
  int comparisons = 0, mismatches = 0;
  // Three consecutive days: query every ten minutes and repaint immediately.
  for (time_t now = 1794787200; now < 1794787200 + 3 * 86400; now += 600) {
    TCMgr fresh;
    fresh.LoadDataSources(sources);
    int freshStation =
        fresh.GetStationIDXbyNameType("Portsmouth", 50.8, -1.1, 'T');
    assert(freshStation > 0);
    TideExtrema expected = ChartExtrema(fresh, freshStation, now);
    for (int repeat = 0; repeat < 2; ++repeat) {
      TideExtrema actual = ChartExtrema(shared, station, now);
      ++comparisons;
      assert(std::isfinite(actual.high) && std::isfinite(actual.low));
      assert(std::isfinite(expected.high) && std::isfinite(expected.low));
      if (std::fabs(actual.high - expected.high) > 0.00001 ||
          std::fabs(actual.low - expected.low) > 0.00001 ||
          actual.highTime != expected.highTime ||
          actual.lowTime != expected.lowTime) {
        if (mismatches++ < 8)
          std::printf(
              "mismatch now=%ld repeated=%d actual %.6f/%ld %.6f/%ld fresh "
              "%.6f/%ld %.6f/%ld\n",
              (long)now, repeat, actual.high, (long)actual.highTime, actual.low,
              (long)actual.lowTime, expected.high, (long)expected.highTime,
              expected.low, (long)expected.lowTime);
      }
    }
  }

  std::printf("Chart sequence: %d comparisons, %d mismatches\n", comparisons,
              mismatches);
  fflush(stdout);
  assert(mismatches == 0);
}
