// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef OCPN_PLUGIN_WX_IMPORT_H
#define OCPN_PLUGIN_WX_IMPORT_H

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace plugin_install {
// Inspect a PE32+ import directory without executing plugin code. PE fields
// are little endian on Windows x64. Only raw bytes within a section are valid.
inline bool ImportsWxCore(std::istream& input, const std::string& expected) {
  input.seekg(0, std::ios::end);
  auto size = input.tellg();
  if (size < 64 || size > 512 * 1024 * 1024) return false;
  std::vector<char> image(static_cast<size_t>(size));
  if (!input.seekg(0).read(image.data(), size)) return false;
  auto get = [&](size_t offset, auto& value) {
    if (offset > image.size() - sizeof(value)) return false;
    std::memcpy(&value, &image[offset], sizeof(value));
    return true;
  };
  uint32_t nt, signature, imports, length;
  uint16_t machine, count, optional, magic;
  if (image[0] != 'M' || image[1] != 'Z' || !get(60, nt) ||
      !get(nt, signature) || signature != 0x4550 || !get(nt + 4, machine) ||
      machine != 0x8664 || !get(nt + 6, count) || !get(nt + 20, optional) ||
      optional < 128 || !get(nt + 24, magic) || magic != 0x20b ||
      !get(nt + 24 + 120, imports) || !get(nt + 24 + 124, length))
    return false;

  auto section = [&](uint32_t rva, size_t& available) -> const char* {
    size_t offset = nt + 24 + optional;
    for (unsigned i = 0; i < count; ++i, offset += 40) {
      uint32_t start, bytes, raw;
      if (!get(offset + 12, start) || !get(offset + 16, bytes) ||
          !get(offset + 20, raw))
        return nullptr;
      if (rva < start || rva - start >= bytes) continue;
      if (raw > image.size() || bytes > image.size() - raw) return nullptr;
      available = bytes - (rva - start);
      return image.data() + raw + (rva - start);
    }
    return nullptr;
  };

  size_t remaining;
  auto entry = section(imports, remaining);
  if (!entry || length > remaining) return false;
  bool matched = false;
  for (; length >= 20; entry += 20, length -= 20) {
    uint32_t name;
    std::memcpy(&name, entry + 12, sizeof(name));
    if (!name) return matched;
    auto dll = section(name, remaining);
    if (!dll) return false;
    auto end = std::find(dll, dll + remaining, '\0');
    if (end == dll + remaining) return false;
    std::string lib(dll, end);
    std::transform(lib.begin(), lib.end(), lib.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    if (lib.find("wxmsw") == 0 && lib.find("_core_") != std::string::npos) {
      if (lib != expected) return false;
      matched = true;
    }
  }
  return false;
}
}  // namespace plugin_install
#endif
