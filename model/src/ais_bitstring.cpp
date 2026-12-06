/***************************************************************************
 *   Copyright (C) 2010 by David S. Register                               *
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
 **************************************************************************/

/**
 * \file
 *
 * Implement ais_bitstring.h -- AIS use bitstring.
 */

#include <cstring>
#include <limits>

#include "model/ais_bitstring.h"

AisBitstring::AisBitstring(const char *str) {
  // Never trust the caller's length: copy at most AIS_MAX_MESSAGE_LEN bytes and
  // leave every bit beyond the payload defined (zero) so that GetInt()/GetStr()
  // on a short message return 0 instead of whatever the stack held.
  memset(bitbytes, 0, sizeof(bitbytes));
  size_t len = strlen(str);
  if (len > AIS_MAX_MESSAGE_LEN) len = AIS_MAX_MESSAGE_LEN;
  byte_length = static_cast<int>(len);
  for (int i = 0; i < byte_length; i++) {
    bitbytes[i] = to_6bit(str[i]);
  }
}

int AisBitstring::GetBitCount() { return byte_length * 6; }

//  Convert printable characters to IEC 6 bit representation
//  according to rules in IEC AIS Specification
unsigned char AisBitstring::to_6bit(const char c) {
  if (c < 0x30) return (unsigned char)-1;
  if (c > 0x77) return (unsigned char)-1;
  if ((0x57 < c) && (c < 0x60)) return (unsigned char)-1;

  unsigned char cp = c;
  cp += 0x28;

  if (cp > 0x80)
    cp += 0x20;
  else
    cp += 0x28;

  return (unsigned char)(cp & 0x3f);
}

int AisBitstring::GetInt(int sp, int len, bool signed_flag) {
  unsigned int acc = 0;
  int s0p = sp - 1;  // to zero base

  int cp, cx, c0;

  for (int i = 0; i < len; i++) {
    acc = acc << 1;
    cp = (s0p + i) / 6;
    cx = (cp >= 0 && cp < byte_length) ? bitbytes[cp] : 0;
    c0 = (cx >> (5 - ((s0p + i) % 6))) & 1;
    if (i == 0 && signed_flag &&
        c0)  // if signed value and first bit is 1, pad with 1's
      acc = ~acc;
    acc |= c0;
  }

  // Accumulate and sign-extend in unsigned arithmetic: shifting a negative
  // signed value is undefined in C++17. Convert the final bit pattern without
  // relying on an out-of-range unsigned-to-signed conversion.
  if (acc <= static_cast<unsigned int>(std::numeric_limits<int>::max()))
    return static_cast<int>(acc);
  return -1 - static_cast<int>(~acc);
}

int AisBitstring::GetStr(int sp, int bit_len, char *dest, int max_len) {
  // char temp_str[85];
  char *temp_str = dest;

  char acc = 0;
  int s0p = sp - 1;  // to zero base

  int k = 0;
  int cp, cx, c0, cs;

  int i = 0;
  while (i < bit_len && k < max_len) {
    acc = 0;
    for (int j = 0; j < 6; j++) {
      acc = acc << 1;
      cp = (s0p + i) / 6;
      cx = (cp >= 0 && cp < byte_length) ? bitbytes[cp] : 0;
      cs = 5 - ((s0p + i) % 6);
      c0 = (cx >> cs) & 1;
      acc |= c0;

      i++;
    }
    temp_str[k] = (char)(acc & 0x3f);

    if (acc < 32) temp_str[k] += 0x40;
    k++;
  }

  temp_str[k] = 0;

  return k;
}
