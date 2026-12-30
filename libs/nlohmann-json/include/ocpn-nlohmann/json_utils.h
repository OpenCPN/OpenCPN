/***************************************************************************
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
 * Non-throwing access to JSON from outside, e.g. files and plugin messages.
 */

#ifndef OCPN_JSON_UTILS_H_
#define OCPN_JSON_UTILS_H_

#include <string>

#include <wx/file.h>
#include <wx/string.h>

#include "ocpn-nlohmann/json.hpp"

/** Parse text, return a discarded value (no members) on errors. */
inline nlohmann::json ParseJson(const wxString &text) {
  // wxWidgets 3.0 (Android) has no ToStdString(conv)
  const auto utf8 = text.ToUTF8();
  return nlohmann::json::parse(utf8.data(), utf8.data() + utf8.length(),
                               nullptr, false);
}

/** Parse a file, return a discarded value (no members) if unreadable. */
inline nlohmann::json ParseJsonFile(const wxString &path) {
  wxFile file(path);
  wxString text;
  if (!file.IsOpened() || !file.ReadAll(&text))
    return nlohmann::json(nlohmann::json::value_t::discarded);
  return ParseJson(text);
}

/** Return v[key], or def if it is missing or has an incompatible type. */
template <typename T>
T JsonGet(const nlohmann::json &v, const char *key, const T &def) {
  try {
    return v.value(key, def);
  } catch (const nlohmann::json::exception &) {
    return def;
  }
}

/** Return string v[key], or an empty string if it is missing or no string. */
inline wxString JsonGetString(const nlohmann::json &v, const char *key) {
  return wxString::FromUTF8(JsonGet(v, key, std::string()).c_str());
}

#endif  // OCPN_JSON_UTILS_H_
