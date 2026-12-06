// SPDX-License-Identifier: GPL-2.0-or-later
// Linux loaded-plugin regression; see canvas_index_plugin.md.
#include "ocpn_plugin.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
extern "C" __attribute__((noinline)) void finish_index_probe(int failures) {
  std::printf("INDEX_EXIT %d\n", failures);
}
class IndexProbe : public opencpn_plugin_121 {
  wxBitmap icon{16, 16};
  bool ready = false, done = false;
  std::shared_ptr<HostApi121> api;

public:
  explicit IndexProbe(void* p) : opencpn_plugin_121(p) {}
  wxBitmap* GetPlugInBitmap() override { return &icon; }
  int Init() override { return WANTS_LATE_INIT | WANTS_OVERLAY_CALLBACK; }
  bool DeInit() override { return true; }
  int GetAPIVersionMajor() override { return 1; }
  int GetAPIVersionMinor() override { return 21; }
  int GetPlugInVersionMajor() override { return 1; }
  int GetPlugInVersionMinor() override { return 0; }
  wxString GetCommonName() override { return "Index probe"; }
  wxString GetShortDescription() override {
    return "Isolated canvas index regression";
  }
  wxString GetLongDescription() override { return GetShortDescription(); }
  void LateInit() override {
    std::shared_ptr<HostApi> host = std::move(GetHostApi());
    api = std::dynamic_pointer_cast<HostApi121>(host);
    ready = bool(api);
  }
  bool RenderOverlayMultiCanvas(wxDC&, PlugIn_ViewPort* vp, int canvas,
                                int) override {
    if (!ready || done || canvas != 0) return false;
    done = true;
    int count = GetCanvasCount(), failures = 0;
    std::printf("INDEX_SETUP canvases=%d\n", count);
    std::fflush(stdout);
    bool ok = true;
    for (int index = 0; index < count; ++index) {
      auto valid = api->GetContextAtPoint(10, 10, index);
      ok = valid &&
           valid->object_type == HostApi121::PiContextObjectType::kObjectChart;
      failures += !ok;
      std::printf("INDEX valid-%d %s\n", index, ok ? "PASS" : "FAIL");
      std::fflush(stdout);
    }
    const char* selected = std::getenv("INDEX_CASE");
    int invalid = selected && std::string(selected) == "end" ? count : -1;
    std::printf("INDEX_CALL %d\n", invalid);
    std::fflush(stdout);
    auto result = api->GetContextAtPoint(0, 0, invalid);
    ok = result &&
         result->object_type ==
             HostApi121::PiContextObjectType::kObjectUnknown &&
         result->object_ident.empty();
    failures += !ok;
    std::printf("INDEX invalid %d %s\n", invalid, ok ? "PASS" : "FAIL");
    std::fflush(stdout);
    finish_index_probe(failures);
    return false;
  }
};
extern "C" DECL_EXP opencpn_plugin* create_pi(void* p) {
  return new IndexProbe(p);
}
extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p) { delete p; }
