/***************************************************************************
 *   Copyright (C) 2026 by OpenCPN developer team                          *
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
 * Implement builtin_plugins.h.
 */

#include "model/builtin_plugins.h"

#include "std_filesystem.h"

static std::vector<BuiltinPlugin>& Plugins() {
  static std::vector<BuiltinPlugin> plugins;
  return plugins;
}

void RegisterBuiltinPlugin(const BuiltinPlugin& plugin) {
  Plugins().push_back(plugin);
}

const std::vector<BuiltinPlugin>& GetBuiltinPlugins() { return Plugins(); }

const BuiltinPlugin* FindBuiltinPlugin(const std::string& path) {
  if (Plugins().empty()) return nullptr;
  const std::string name = fs::path(path).filename().string();
  for (const auto& p : Plugins())
    if (p.file_name == name) return &p;
  return nullptr;
}
