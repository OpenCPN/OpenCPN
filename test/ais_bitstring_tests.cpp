/***************************************************************************
 * Copyright (C) 2026 by the OpenCPN Authors                                 *
 * This program is free software; you can redistribute it and/or modify it  *
 * under the terms of the GNU General Public License version 2 or later.    *
 **************************************************************************/

#include <cstdint>
#include <limits>
#include <string>

#include <gtest/gtest.h>

#include "model/ais_bitstring.h"

namespace {

// Construct an armoured field from its non-negative two's-complement value.
// Prefix/suffix bits exercise fields crossing six-bit character boundaries.
std::string EncodeField(int start, int width, uint64_t value) {
  std::string bits(start - 1, '0');
  for (int i = width - 1; i >= 0; --i) bits += ((value >> i) & 1) ? '1' : '0';
  while (bits.size() % 6) bits += '0';
  std::string payload;
  for (size_t i = 0; i < bits.size(); i += 6) {
    unsigned digit = std::stoul(bits.substr(i, 6), nullptr, 2);
    payload += static_cast<char>(digit + (digit < 40 ? 48 : 56));
  }
  return payload;
}

}  // namespace

TEST(AisBitstring, SignedFieldBoundaries) {
  for (int width = 1; width <= 32; ++width) {
    const int64_t sign = int64_t{1} << (width - 1);
    for (int64_t expected : {-sign, int64_t{-1}, int64_t{0}, sign - 1}) {
      const uint64_t raw =
          expected < 0 ? (uint64_t{1} << width) + expected : expected;
      for (int start : {1, 5, 6, 7, 117}) {
        SCOPED_TRACE(::testing::Message() << "width=" << width << " start="
                                          << start << " value=" << expected);
        AisBitstring message(EncodeField(start, width, raw).c_str());
        EXPECT_EQ(message.GetInt(start, width, true), expected);
      }
    }
  }
}

TEST(AisBitstring, AreaNoticeCoordinates) {
  // Area notice positions use signed 25/24-bit (DAC 1) or 28/27-bit
  // (DAC 366) fields. Include west/south and east/north positions.
  for (int width : {24, 25, 27, 28}) {
    for (int expected : {-1234567, -1, 0, 1234567}) {
      const uint64_t raw =
          expected < 0 ? (uint64_t{1} << width) + expected : expected;
      AisBitstring message(EncodeField(117, width, raw).c_str());
      EXPECT_EQ(message.GetInt(117, width, true), expected);
    }
  }
}

TEST(AisBitstring, UnsignedFieldsAndZeroPadding) {
  for (int width = 1; width <= 31; ++width) {
    const uint64_t raw = (uint64_t{1} << width) - 1;
    AisBitstring message(EncodeField(5, width, raw).c_str());
    EXPECT_EQ(message.GetInt(5, width), raw);
  }
  AisBitstring message("w");
  EXPECT_EQ(message.GetInt(1, 6), 63);
  EXPECT_EQ(message.GetInt(1, 6, true), -1);
  EXPECT_EQ(message.GetInt(1, 8, true), -4);
  EXPECT_EQ(message.GetInt(7, 28, true), 0);
  EXPECT_EQ(message.GetInt(1, 0, true), 0);
}
