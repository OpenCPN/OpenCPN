// SPDX-License-Identifier: GPL-2.0-or-later
// Linux loaded-plugin regression; see routepoint_context_plugin.md.
#include "ocpn_plugin.h"
#include <cstdio>
#include <memory>
extern "C" __attribute__((noinline)) void finish_context_probe(int failures) {
  std::printf("PROBE_EXIT %d\n", failures);
}
class ContextProbe : public opencpn_plugin_121 {
  wxBitmap icon{16, 16};
  bool ready = false, done = false;
  std::shared_ptr<HostApi121> api;

public:
  explicit ContextProbe(void* p) : opencpn_plugin_121(p) {}
  wxBitmap* GetPlugInBitmap() override { return &icon; }
  int Init() override { return WANTS_LATE_INIT | WANTS_OVERLAY_CALLBACK; }
  bool DeInit() override { return true; }
  int GetAPIVersionMajor() override { return 1; }
  int GetAPIVersionMinor() override { return 21; }
  int GetPlugInVersionMajor() override { return 1; }
  int GetPlugInVersionMinor() override { return 0; }
  wxString GetCommonName() override { return "Context probe"; }
  wxString GetShortDescription() override {
    return "Isolated context API regression";
  }
  wxString GetLongDescription() override { return GetShortDescription(); }
  void LateInit() override {
    std::shared_ptr<HostApi> host = std::move(GetHostApi());
    api = std::dynamic_pointer_cast<HostApi121>(host);
    PlugIn_Waypoint a(50.80, -1.10, "circle", "A", "probe-point-a");
    PlugIn_Waypoint b(50.84, -1.10, "circle", "B", "probe-point-b");
    PlugIn_Route route;
    route.m_GUID = "probe-route";
    route.m_NameString = "Regression route";
    route.pWaypointList->Append(&a);
    route.pWaypointList->Append(&b);
    PlugIn_Waypoint mark(50.78, -1.14, "circle", "Mark", "probe-mark");
    mark.m_IsVisible = true;
    bool routeAdded = AddPlugInRoute(&route, false),
         markAdded = AddSingleWaypoint(&mark, false);
    std::printf("SETUP route=%d mark=%d api=%d\n", routeAdded, markAdded,
                bool(api));
    std::fflush(stdout);
    ready = routeAdded && markAdded && bool(api);
  }
  bool RenderOverlayMultiCanvas(wxDC&, PlugIn_ViewPort* vp, int canvas,
                                int) override {
    if (!ready || done || canvas != 0) return false;
    done = true;
    struct Test {
      const char* label;
      double lat, lon;
      int type;
      const char* id;
    };
    Test tests[] = {{"route-start", 50.80, -1.10, 1, "probe-point-a"},
                    {"route-end", 50.84, -1.10, 1, "probe-point-b"},
                    {"route-segment", 50.82, -1.10, 2, "probe-route"},
                    {"isolated-mark", 50.78, -1.14, 1, "probe-mark"},
                    {"empty", 50.75, -1.18, 0, ""}};
    int failures = 0;
    for (const auto& t : tests) {
      wxPoint p;
      GetCanvasPixLL(vp, &p, t.lat, t.lon);
      auto actual = api->GetContextAtPoint(p.x, p.y, canvas);
      bool inview =
          p.x >= 0 && p.y >= 0 && p.x < vp->pix_width && p.y < vp->pix_height;
      bool ok = inview && int(actual->object_type) == t.type &&
                actual->object_ident == t.id;
      failures += !ok;
      std::printf(
          "CONTEXT %s pixel=%d,%d inview=%d actual=%d/%s expected=%d/%s %s\n",
          t.label, p.x, p.y, inview, int(actual->object_type),
          actual->object_ident.c_str(), t.type, t.id, ok ? "PASS" : "FAIL");
    }
    std::printf("CONTEXT_RESULT failures=%d\n", failures);
    std::fflush(stdout);
    finish_context_probe(failures);
    return false;
  }
};
extern "C" DECL_EXP opencpn_plugin* create_pi(void* p) {
  return new ContextProbe(p);
}
extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p) { delete p; }
