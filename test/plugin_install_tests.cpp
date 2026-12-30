// SPDX-License-Identifier: GPL-2.0-or-later
#include <gtest/gtest.h>

#include <sstream>

#include "../model/src/plugin_install_transaction.h"
#include "../model/src/plugin_wx_import.h"

namespace {
using plugin_install::Transaction;

std::string Contents(const std::filesystem::path& file) {
  std::ifstream input(file);
  return std::string(std::istreambuf_iterator<char>(input), {});
}

TEST(PluginInstall, StagingDoesNotChangeInstalledFiles) {
  Transaction fixture;
  auto dll = fixture.Stage("old.dll");
  std::ofstream(dll) << "working";
  {
    Transaction update;
    update.Write(dll, "incompatible");
    EXPECT_EQ(Contents(dll), "working");
  }
  EXPECT_EQ(Contents(dll), "working");
}

TEST(PluginInstall, SuccessfulReplacementRetiresObsoleteFiles) {
  Transaction fixture;
  auto dll = fixture.Stage("plugin.dll");
  auto data = fixture.Stage("data");
  auto manifest = fixture.Stage("manifest");
  std::ofstream(dll) << "original";
  std::ofstream(data) << "obsolete";
  Transaction update;
  update.Write(dll, "new");
  update.Write(manifest, "new manifest");
  update.Retire(dll);
  update.Retire(data);
  update.Commit();
  EXPECT_EQ(Contents(dll), "new");
  EXPECT_EQ(Contents(manifest), "new manifest");
  EXPECT_FALSE(std::filesystem::exists(data));
}

TEST(PluginInstall, FailedCommitRestoresFilesAndMetadata) {
  Transaction fixture;
  auto dll = fixture.Stage("plugin.dll");
  auto data = fixture.Stage("data");
  auto added = fixture.Stage("added");
  auto manifest = fixture.Stage("manifest");
  std::ofstream(dll) << "working";
  std::ofstream(data) << "keep";
  std::ofstream(manifest) << "installed";
  Transaction update;
  update.Write(dll, "replacement");
  update.Retire(data);
  update.Write(added, "new");
  // Losing the staged manifest forces failure after the old manifest moves.
  update.Stage(manifest);
  EXPECT_THROW(update.Commit(), std::filesystem::filesystem_error);
  EXPECT_EQ(Contents(dll), "working");
  EXPECT_EQ(Contents(data), "keep");
  EXPECT_EQ(Contents(manifest), "installed");
  EXPECT_FALSE(std::filesystem::exists(added));
}

TEST(PluginInstall, RejectsDuplicateWindowsTargets) {
  Transaction update;
  update.Stage("plugins/Some_pi.dll");
  EXPECT_THROW(update.Stage("plugins/some_PI.dll"), std::runtime_error);
}

// Minimal PE32+ fixture with one import descriptor and its terminator.
std::string Image(const std::string& library) {
  std::string image(1024, 0);
  auto put = [&](size_t at, uint32_t value) {
    std::memcpy(&image[at], &value, sizeof(value));
  };
  image.replace(0, 2, "MZ");
  put(60, 64);
  put(64, 0x4550);
  put(68, 0x18664);  // AMD64, one section
  put(84, 240);
  put(88, 0x20b);
  put(88 + 120, 4096);
  put(88 + 124, 40);
  put(328 + 12, 4096);
  put(328 + 16, 512);
  put(328 + 20, 512);
  put(512 + 12, 4096 + 64);
  image.replace(512 + 64, library.size(), library);
  return image;
}

TEST(PluginInstall, RequiresMatchingWindowsX64WxImport) {
  const std::string core = "wxmsw34u_core_vc14x_x64.dll";
  auto accepts = [&](const std::string& image) {
    std::istringstream input(image);
    return plugin_install::ImportsWxCore(input, core);
  };
  EXPECT_TRUE(accepts(Image(core)));
  EXPECT_TRUE(accepts(Image("WXMSW34U_CORE_VC14X_X64.DLL")));
  EXPECT_FALSE(accepts(Image("wxmsw334u_core_vc14x_x64.dll")));
  EXPECT_FALSE(accepts(Image("wxmsw32u_core_vc14x_x64.dll")));
  EXPECT_FALSE(accepts(Image("wxmsw34u_core_vc14x.dll")));
  EXPECT_FALSE(accepts(Image("kernel32.dll") + core));
  EXPECT_FALSE(accepts(Image(core).substr(0, 256)));
  auto wrong_arch = Image(core);
  wrong_arch[68] = 0x4c;
  wrong_arch[69] = 1;
  EXPECT_FALSE(accepts(wrong_arch));
}
}  // namespace
