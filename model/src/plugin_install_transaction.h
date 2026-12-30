// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef OCPN_PLUGIN_INSTALL_TRANSACTION_H
#define OCPN_PLUGIN_INSTALL_TRANSACTION_H

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace plugin_install {
namespace fs = std::filesystem;

inline std::string Key(const fs::path& path) {
  auto s = path.lexically_normal().generic_string();
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return s;
}

// Files are staged before unloading the plugin. Keep the originals until
// the payload AND all records have been replaced. If rollback itself fails,
// retain the backup directory for manual recovery.
class Transaction {
public:
  Transaction() {
    auto temp = fs::temp_directory_path();
    std::random_device random;
    for (int i = 0; i < 10; ++i) {
      root = temp / ("ocpn-install-" + std::to_string(random()));
      if (fs::create_directory(root)) return;
    }
    throw std::runtime_error("Cannot create plugin staging directory");
  }
  Transaction(const Transaction&) = delete;
  Transaction& operator=(const Transaction&) = delete;
  ~Transaction() {
    std::error_code ec;
    if (!keep) fs::remove_all(root, ec);
  }

  fs::path Stage(const fs::path& target) {
    if (!targets.emplace(Key(target), files.size()).second)
      throw std::runtime_error("Duplicate plugin file " + target.string());
    auto id = std::to_string(files.size());
    files.push_back({target, root / id, root / ("old-" + id)});
    return files.back().staged;
  }

  void Write(const fs::path& target, const std::string& text) {
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(Stage(target));
    out << text;
    out.close();
  }

  void Retire(const fs::path& target) {
    if (targets.count(Key(target)) || !fs::is_regular_file(target)) return;
    Stage(target);
    files.back().staged.clear();
  }

  void Commit() {
    try {
      for (auto& file : files) {
        fs::create_directories(file.target.parent_path());
        if (fs::exists(file.target)) {
          if (!fs::is_regular_file(file.target) || fs::is_symlink(file.target))
            throw std::runtime_error("Invalid target " + file.target.string());
          fs::rename(file.target, file.backup);
          file.saved = true;
        }
        if (!file.staged.empty()) {
          fs::rename(file.staged, file.target);
          file.installed = true;
        }
      }
    } catch (...) {
      for (auto it = files.rbegin(); it != files.rend(); ++it) {
        std::error_code ec;
        if (it->installed) fs::remove(it->target, ec);
        if (it->saved) fs::rename(it->backup, it->target, ec);
        if (ec) keep = true;
      }
      if (keep)
        throw std::runtime_error("Restore plugin backup from " + root.string());
      throw;
    }
  }

private:
  struct Entry {
    fs::path target, staged, backup;
    bool saved = false, installed = false;
  };
  bool keep = false;
  fs::path root;
  std::vector<Entry> files;
  std::map<std::string, size_t> targets;
};
}  // namespace plugin_install
#endif
