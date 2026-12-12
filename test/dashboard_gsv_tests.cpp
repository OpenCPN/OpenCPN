// Tests for the NMEA 0183 parser used by the dashboard plugin. The plugin
// carries its own copy of the parser (plugins/dashboard_pi/src/nmea0183),
// separate from libs/nmea0183, so it is built into its own test program.
#include <string>

#include <gtest/gtest.h>
#include <wx/string.h>

#include "nmea0183.h"

static std::string WithChecksum(const std::string& body) {
  unsigned char c = 0;
  for (size_t i = 1; i < body.size(); i++) c ^= (unsigned char)body[i];
  char hex[4];
  snprintf(hex, sizeof hex, "*%02X", c);
  return body + hex;
}

static bool Feed(NMEA0183& n, const std::string& s) {
  wxString w(s.c_str());
  n << w;
  return n.PreParse() && n.Parse();
}

// Four satellite blocks (19 fields) and the NMEA 4.1 form (20 fields) parse.
TEST(DashboardGsv, FourBlocksParse) {
  NMEA0183 n;
  EXPECT_TRUE(Feed(n, WithChecksum("$GPGSV,3,1,11,03,03,111,00,04,15,270,00,"
                                   "06,01,010,00,13,06,292,00")));
  EXPECT_EQ(n.Gsv.SatInfo[3].SatNumber, 13);
  EXPECT_TRUE(Feed(n, WithChecksum("$GPGSV,3,1,11,03,03,111,00,04,15,270,00,"
                                   "06,01,010,00,13,06,292,00,1")));
  EXPECT_EQ(n.Gsv.SatInfo[3].AzimuthDegreesTrue, 292);
}

// A fifth block must not be written past SatInfo[], where the next parser
// object (Hdm) lives. Without the bound the HDM parse below crashes.
TEST(DashboardGsv, FifthBlockDoesNotTouchNeighbour) {
  NMEA0183 n;
  Feed(n, WithChecksum("$GPGSV,1,1,05,01,02,03,04,05,06,07,08,09,10,11,12,13,"
                       "14,15,16,17,1094795585,16705,20"));
  EXPECT_TRUE(Feed(n, WithChecksum("$HCHDM,123.4,M")));
  EXPECT_DOUBLE_EQ(n.Hdm.DegreesMagnetic, 123.4);
}

// A sentence with hundreds of blocks must be rejected, not written out.
TEST(DashboardGsv, LongSentenceRejected) {
  auto* n = new NMEA0183();
  EXPECT_FALSE(Feed(*n, WithChecksum("$GPGSV,1,1,99" + std::string(1997, ','))));
  delete n;
}
