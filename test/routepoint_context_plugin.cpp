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
  std::shared_ptr<HostApi123> api;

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
    api = std::dynamic_pointer_cast<HostApi123>(host);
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
    // A hidden route also contains A. It must not displace the visible one.
    PlugIn_Route_ExV2 hidden;
    hidden.m_GUID = "probe-hidden";
    hidden.m_NameString = "Hidden route";
    hidden.m_isVisible = false;
    hidden.pWaypointList->Append(
        new PlugIn_Waypoint_ExV2(50.80, -1.10, "circle", "A", "probe-point-a"));
    hidden.pWaypointList->Append(
        new PlugIn_Waypoint_ExV2(50.76, -1.10, "circle", "D", "probe-point-d"));
    const bool hidden_added = AddPlugInRouteExV2(&hidden, false);
    PlugIn_Waypoint on_leg(50.83, -1.10, "circle", "On leg", "probe-on-leg");
    on_leg.m_IsVisible = true;
    const bool on_leg_added = AddSingleWaypoint(&on_leg, false);
    PlugIn_Route_ExV2 shared;
    shared.m_GUID = "probe-shared-route";
    shared.m_NameString = "Second route";
    shared.pWaypointList->Append(
        new PlugIn_Waypoint_ExV2(50.80, -1.10, "circle", "A", "probe-point-a"));
    shared.pWaypointList->Append(
        new PlugIn_Waypoint_ExV2(50.80, -1.04, "circle", "C", "probe-point-c"));
    const bool shared_added = AddPlugInRouteExV2(&shared, false);
    std::printf("SETUP route=%d mark=%d shared=%d api=%d\n", routeAdded,
                markAdded, shared_added, bool(api));
    std::fflush(stdout);
    ready = routeAdded && markAdded && shared_added && hidden_added &&
            on_leg_added && bool(api);
  }
  bool RenderOverlayMultiCanvas(wxDC&, PlugIn_ViewPort* vp, int canvas,
                                int) override {
    if (!ready || done || canvas != 0) return false;
    done = true;
    using Type = HostApi121::PiContextObjectType;
    int failures = 0;
    auto check = [&](const char* label, double lat, double lon, Type type,
                     const char* object_id, const char* route_id) {
      wxPoint p;
      GetCanvasPixLL(vp, &p, lat, lon);
      auto legacy = api->GetContextAtPoint(p.x, p.y, canvas);
      auto actual = api->GetContextAtPointEx(p.x, p.y, canvas);
      const bool in_view =
          p.x >= 0 && p.y >= 0 && p.x < vp->pix_width && p.y < vp->pix_height;
      const bool ok =
          in_view && legacy->object_type == type &&
          legacy->object_ident == object_id && actual->object_type == type &&
          actual->object_ident == object_id && actual->route_ident == route_id;
      failures += !ok;
      std::printf("CONTEXT %s legacy=%d/%s extended=%d/%s/%s %s\n", label,
                  int(legacy->object_type), legacy->object_ident.c_str(),
                  int(actual->object_type), actual->object_ident.c_str(),
                  actual->route_ident.c_str(), ok ? "PASS" : "FAIL");
    };
    check("shared-point-first-visible", 50.80, -1.10, Type::kObjectRoutepoint,
          "probe-point-a", "probe-route");
    check("route-end", 50.84, -1.10, Type::kObjectRoutepoint, "probe-point-b",
          "probe-route");
    check("second-route-end", 50.80, -1.04, Type::kObjectRoutepoint,
          "probe-point-c", "probe-shared-route");
    check("route-segment", 50.82, -1.10, Type::kObjectRoutesegment,
          "probe-route", "");
    check("isolated-mark", 50.78, -1.14, Type::kObjectRoutepoint, "probe-mark",
          "");
    check("empty-chart", 50.75, -1.18, Type::kObjectChart, "", "");
    check("mark-over-leg", 50.83, -1.10, Type::kObjectRoutepoint,
          "probe-on-leg", "");
    check("hidden-leg", 50.78, -1.10, Type::kObjectChart, "", "");
    if (api->ActivateRoutePI("probe-shared-route", true)) {
      check("shared-point-active-route", 50.80, -1.10, Type::kObjectRoutepoint,
            "probe-point-a", "probe-shared-route");
      check("unrelated-active-route", 50.84, -1.10, Type::kObjectRoutepoint,
            "probe-point-b", "probe-route");
      if (!api->ActivateRoutePI("probe-shared-route", false)) ++failures;
      check("shared-point-after-deactivation", 50.80, -1.10,
            Type::kObjectRoutepoint, "probe-point-a", "probe-route");
    } else {
      ++failures;
      std::printf("CONTEXT activate-second-route FAIL\n");
    }
    if (api->ActivateRoutePI("probe-hidden", true)) {
      auto active = api->GetRoute("probe-hidden");
      if (!active || active->m_isVisible || !active->m_isActive) {
        ++failures;
        std::printf("CONTEXT hidden-route-setup FAIL\n");
      }
      check("hidden-active-shared", 50.80, -1.10, Type::kObjectRoutepoint,
            "probe-point-a", "probe-route");
      check("hidden-active-end", 50.76, -1.10, Type::kObjectChart, "", "");
      api->ActivateRoutePI("probe-hidden", false);
    } else {
      ++failures;
      std::printf("CONTEXT activate-hidden-route FAIL\n");
    }
    for (int invalid_canvas : {-1, 99}) {
      auto context = api->GetContextAtPointEx(0, 0, invalid_canvas);
      const bool ok = context->object_type == Type::kObjectUnknown &&
                      context->object_ident.empty() &&
                      context->route_ident.empty();
      failures += !ok;
      std::printf("CONTEXT invalid-canvas-%d %s\n", invalid_canvas,
                  ok ? "PASS" : "FAIL");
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
