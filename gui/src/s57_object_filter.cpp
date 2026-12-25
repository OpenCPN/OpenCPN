/**************************************************************************
 *   Copyright (C) 2026 Solarboaters                                        *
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

#include <wx/wx.h>
#include <wx/config.h>
#include "s52s57.h"
#include "s57_object_filter.h"

namespace {
wxString FilterKey(const char* name) {
  const wxString acronym(name, wxConvUTF8, OBJL_NAME_LEN);
  if (acronym == acronym.Upper()) return "viz" + acronym;

  // wxFileConfig keys are case-insensitive. Encode non-uppercase acronyms
  // so inland classes cannot overwrite their S-57 counterparts.
  wxString key("viz_");
  for (int i = 0; i < OBJL_NAME_LEN; ++i)
    key += wxString::Format("%02X", static_cast<unsigned char>(name[i]));
  return key;
}

wxString FilterName(const wxString& key) {
  wxString name;
  if (key.StartsWith("viz_", &name)) {
    if (name.length() != 2 * OBJL_NAME_LEN) return {};
    wxString decoded;
    for (int i = 0; i < OBJL_NAME_LEN; ++i) {
      unsigned long value;
      if (!name.Mid(2 * i, 2).ToULong(&value, 16) || value == 0 || value > 127)
        return {};
      decoded += static_cast<char>(value);
    }
    return decoded;
  }
  if (key.StartsWith("viz", &name) && name.length() == OBJL_NAME_LEN)
    return name;
  return {};
}
}  // namespace

void LoadS57ObjectFilters(wxConfigBase& config, wxArrayPtrVoid& objects) {
  config.SetPath("/Settings/ObjectFilter");
  wxString key;
  long index;
  for (bool more = config.GetFirstEntry(key, index); more;
       more = config.GetNextEntry(key, index)) {
    const wxString name = FilterName(key);
    long visibility;
    if (name.empty() || !config.Read(key, &visibility)) continue;

    OBJLElement* found = nullptr;
    for (auto object : objects) {
      auto element = static_cast<OBJLElement*>(object);
      if (strncmp(element->OBJLName, name.mb_str(), OBJL_NAME_LEN) == 0) {
        found = element;
        break;
      }
    }
    if (!found) {
      found = static_cast<OBJLElement*>(calloc(1, sizeof(OBJLElement)));
      memcpy(found->OBJLName, name.mb_str(), OBJL_NAME_LEN);
      objects.Add(found);
    }
    found->nViz = visibility;
  }
}

void SaveS57ObjectFilters(wxConfigBase& config, const wxArrayPtrVoid& objects) {
  // Replace this owned section to remove legacy case-colliding entries.
  config.DeleteGroup("/Settings/ObjectFilter");
  config.SetPath("/Settings/ObjectFilter");
  for (auto object : objects) {
    auto element = static_cast<OBJLElement*>(object);
    config.Write(FilterKey(element->OBJLName), element->nViz);
  }
}
