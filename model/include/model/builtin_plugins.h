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
 * Plugins linked into the executable instead of loaded from a library file.
 *
 * A platform that cannot load plugin libraries at run time links its system
 * plugins into the executable and registers them here. The PluginLoader then
 * offers them as if they were files in the last plugin directory. The list is
 * empty unless something registers a plugin.
 */

#ifndef BUILTIN_PLUGINS_H
#define BUILTIN_PLUGINS_H

#include <string>
#include <vector>

class opencpn_plugin;

/** A plugin linked into the executable. */
struct BuiltinPlugin {
  /** File name the plugin would have as a library, e.g. "libgrib_pi.dylib". */
  std::string file_name;
  /** The plugin's create_pi(). */
  opencpn_plugin* (*create)(void*);
  /** The plugin's destroy_pi(). */
  void (*destroy)(opencpn_plugin*);
};

/** Add a plugin; called before the plugins are loaded. */
void RegisterBuiltinPlugin(const BuiltinPlugin& plugin);

/** All registered plugins, in the order of registration. */
const std::vector<BuiltinPlugin>& GetBuiltinPlugins();

/**
 * Return the plugin whose file_name is the file name of path, or nullptr when
 * there is none. Only the file name is compared, so a real library with the
 * same name in another directory is also taken as the registered plugin.
 */
const BuiltinPlugin* FindBuiltinPlugin(const std::string& path);

#endif  // BUILTIN_PLUGINS_H
