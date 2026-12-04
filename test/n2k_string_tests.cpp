/***************************************************************************
 * Copyright (C) 2026 by the OpenCPN Authors                                 *
 * This program is free software; you can redistribute it and/or modify it  *
 * under the terms of the GNU General Public License version 2 or later.    *
 **************************************************************************/

#include <cstring>
#include <gtest/gtest.h>
#include "N2kMessages.h"

namespace {
tN2kMsg Message(unsigned long pgn, int prefix, unsigned char length) {
  tN2kMsg message;
  message.SetPGN(pgn);
  for (int i = 0; i < prefix; ++i) message.AddByte(0);
  message.AddByte(length);
  message.AddByte(1);  // ASCII
  return message;
}
}  // namespace

// Regression for OpenCPN #5588: lengths below two used to underflow and hang.
TEST(N2kStrings, RejectZeroLengthAtonName) {
  auto message = Message(129041, 26, 0);
  tN2kAISAtoNReportData data;
  EXPECT_FALSE(ParseN2kPGN129041(message, data));
  EXPECT_STREQ(data.AtoNName, "");
}

TEST(N2kStrings, RejectOneLengthAtonName) {
  auto message = Message(129041, 26, 1);
  tN2kAISAtoNReportData data;
  EXPECT_FALSE(ParseN2kPGN129041(message, data));
  EXPECT_STREQ(data.AtoNName, "");
}

TEST(N2kStrings, RejectTruncatedAtonNames) {
  for (unsigned char length : {3, 255}) {
    auto message = Message(129041, 26, length);
    tN2kAISAtoNReportData data;
    EXPECT_FALSE(ParseN2kPGN129041(message, data));
    EXPECT_STREQ(data.AtoNName, "");
  }
}

TEST(N2kStrings, OtherVariableStringCallersRejectInvalidLengths) {
  for (unsigned char length : {0, 1, 3, 255}) {
    auto safety = Message(129802, 6, length);
    uint8_t id;
    tN2kAISRepeat repeat;
    uint32_t source;
    tN2kAISTransceiverInformation transceiver;
    char text[16] = "old";
    size_t capacity = sizeof(text);
    EXPECT_FALSE(ParseN2kPGN129802(safety, id, repeat, source, transceiver,
                                   text, capacity));
    EXPECT_STREQ(text, "");
    EXPECT_EQ(capacity, 0u);

    auto station = Message(130323, 26, length);
    tN2kMeteorlogicalStationData data;
    EXPECT_FALSE(ParseN2kPGN130323(station, data));

    // A valid first string must not hide a malformed second string.
    auto second = Message(130323, 26, 2);
    second.AddByte(length);
    second.AddByte(1);
    EXPECT_FALSE(ParseN2kPGN130323(second, data));
  }
}

TEST(N2kStrings, ValidEmptyAndNonemptyNames) {
  for (const char *name : {"", "Harbour buoy"}) {
    tN2kMsg message;
    tN2kAISAtoNReportData original;
    original.SetAtoNName(name);
    SetN2kPGN129041(message, original);
    tN2kAISAtoNReportData parsed;
    ASSERT_TRUE(ParseN2kPGN129041(message, parsed));
    EXPECT_STREQ(parsed.AtoNName, name);
  }
  auto station = Message(130323, 26, 2);
  station.AddVarStr("Station");
  tN2kMeteorlogicalStationData data;
  ASSERT_TRUE(ParseN2kPGN130323(station, data));
  EXPECT_STREQ(data.StationID, "");
  EXPECT_STREQ(data.StationName, "Station");

  auto safety = Message(129802, 6, 4);
  safety.AddByte('O');
  safety.AddByte('K');
  uint8_t id;
  tN2kAISRepeat repeat;
  uint32_t source;
  tN2kAISTransceiverInformation transceiver;
  char text[8];
  size_t capacity = sizeof(text);
  ASSERT_TRUE(ParseN2kPGN129802(safety, id, repeat, source, transceiver, text,
                                capacity));
  EXPECT_STREQ(text, "OK");
}

TEST(N2kStrings, NullAndShortBuffersStillConsumeValidStrings) {
  tN2kMsg message;
  message.AddVarStr("Hello");
  message.AddVarStr("Next");
  for (size_t capacity : {0u, 1u, 3u, 16u}) {
    int index = 0;
    char text[16] = "old";
    size_t length = capacity;
    ASSERT_TRUE(message.GetVarStr(length, text, index));
    EXPECT_EQ(length, 5u);
    EXPECT_EQ(index, 7);
    if (capacity == 1) EXPECT_STREQ(text, "");
    if (capacity == 3) EXPECT_STREQ(text, "He");
    if (capacity == 16) EXPECT_STREQ(text, "Hello");
  }
  int index = 0;
  size_t length = 0;
  ASSERT_TRUE(message.GetVarStr(length, nullptr, index));
  EXPECT_EQ(length, 5u);
  EXPECT_EQ(index, 7);
  char next[8];
  length = sizeof(next);
  ASSERT_TRUE(message.GetVarStr(length, next, index));
  EXPECT_STREQ(next, "Next");
}

TEST(N2kStrings, InvalidHeadersAndBounds) {
  for (unsigned char length : {0, 1, 3, 255}) {
    auto message = Message(129041, 0, length);
    int index = 0;
    size_t capacity = 0;
    EXPECT_FALSE(message.GetVarStr(capacity, nullptr, index));
    EXPECT_EQ(capacity, 0u);
    EXPECT_LE(index, message.DataLen);
  }
  tN2kMsg missing;
  for (int start : {-1, 0, 1}) {
    int index = start;
    char text[8] = "old";
    size_t capacity = sizeof(text);
    EXPECT_FALSE(missing.GetVarStr(capacity, text, index));
    EXPECT_EQ(capacity, 0u);
    EXPECT_STREQ(text, "");
  }
  auto unsupported = Message(129041, 0, 2);
  unsupported.Data[1] =
      0;  // UCS-2 remains unsupported in this vendored version.
  int index = 0;
  char text[8] = "old";
  size_t capacity = sizeof(text);
  EXPECT_FALSE(unsupported.GetVarStr(capacity, text, index));
  EXPECT_EQ(capacity, 0u);
  EXPECT_STREQ(text, "");
}
