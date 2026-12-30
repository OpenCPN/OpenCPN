// SPDX-License-Identifier: GPL-2.0-or-later
// Run only in an isolated profile with NOAA US5OAKFG as the sole ENC.
void RunEncProbe(HostApi123& api, const char* path) {
  using Clock = std::chrono::steady_clock;
  using Api = HostApi123;
  std::ofstream log(path, std::ios::app);
  auto elapsed = [](Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start)
        .count();
  };
  auto leg = [&](const char* name, double lat, double from, double to,
                 double margin = 0, double required = 2.5,
                 bool worker = false) {
    Api::NavigationSafetyProfile p{};
    p.check_depth = required > 0;
    p.minimum_charted_depth_m = required;
    p.land_margin_nm = margin;
    Api::NavigationRouteSafetyResult r{};
    auto start = Clock::now();
    auto query = [&] {
      api.CheckNavigationRoute(p, {{lat, from}, {lat, to}}, &r);
    };
    if (worker)
      std::thread(query).join();
    else
      query();
    log << name << " " << margin << " "
        << (r.segments.empty() ? -1 : r.segments[0].status) << " "
        << elapsed(start) << " " << r.complete << " " << r.safe << std::endl;
    if (!r.segments.empty())
      log << "# " << name << " " << r.segments[0].message << std::endl;
    return r.complete;
  };
  if (const auto* batch = std::getenv("CHART_SAFETY_ENC_BATCH")) {
    std::ifstream data(batch);
    double lat, x, y, margin;
    std::string name;
    while (data >> name >> lat >> x >> y >> margin) {
      leg(name.c_str(), lat, x, y, margin);
      if (enc_round < 2) break;
    }
    if (++enc_round < 3) {
      StartOnce(3000);
      return;
    }
    log << "done" << std::endl;
    if (auto* window = wxTheApp->GetTopWindow())
      wxQueueEvent(window,
                   new wxCloseEvent(wxEVT_CLOSE_WINDOW, window->GetId()));
    return;
  }
  if (std::getenv("CHART_SAFETY_WORKER_FIRST")) {
    if (!leg("deep", 37.815, -122.45, -122.43, 0, 2.5, true) &&
        enc_round < 30) {
      Api::SegmentSafetyRequestServiceResult s{};
      s.struct_size = sizeof(s);
      api.ServicePendingSegmentSafetyRequests(1, 50, &s);
      ++enc_round;
      StartOnce(250);
      return;
    }
  } else {
    leg("deep", 37.815, -122.45, -122.43);
  }
  if (++enc_round < 3) {
    StartOnce(3000);
    return;
  }
  for (int i = 0; i < 100; ++i) {
    if (leg("worker", 37.85, -122.465, -122.445, 0, 2.5, true)) break;
    Api::SegmentSafetyRequestServiceResult s{};
    s.struct_size = sizeof(s);
    auto start = Clock::now();
    const int budget = std::getenv("CHART_SAFETY_SHORT_BUDGET") ? 1 : 50;
    api.ServicePendingSegmentSafetyRequests(100, budget, &s);
    log << "service " << s.pending_after << " " << elapsed(start) << std::endl;
  }
  // Search uses the non-forced API, unlike final route validation. A
  // positive margin needs several grids and exercises resumable service.
  Api::SegmentSafetyOptions search{};
  search.struct_size = sizeof(search);
  search.check_land = search.check_depth = 1;
  search.minimum_depth_m = 2.5;
  search.safety_margin_nm = .4;
  for (int i = 0; i < 200; ++i) {
    Api::SegmentSafetyResult result{};
    result.struct_size = sizeof(result);
    std::thread([&] {
      api.CheckSegmentSafety(37.85, -122.465, 37.85, -122.445, &search, &result);
    }).join();
    log << "search " << result.status << std::endl;
    if (result.status != Api::kSegmentSafetyPendingData) break;
    Api::SegmentSafetyRequestServiceResult service{};
    service.struct_size = sizeof(service);
    api.ServicePendingSegmentSafetyRequests(
        16, std::getenv("CHART_SAFETY_SHORT_BUDGET") ? 1 : 50, &service);
    log << "demand " << service.requests_serviced << " " << service.masks_built
        << " " << service.requests_failed << std::endl;
  }
  for (double margin : {0., .1, .15, .2, .25, .4})
    leg("margin", 37.815, -122.45, -122.43, margin);
  leg("island", 37.8267, -122.43, -122.416);
  leg("land", 37.8267, -122.43, -122.416, 0, 0);
  leg("shallow", 37.86, -122.474, -122.471);
  leg("shoal_draft", 37.86, -122.474, -122.471, 0, 1.5);
  leg("obstruction", 37.8083455, -122.4545422, -122.4515422);
  leg("north", 37.8095455, -122.4545422, -122.4515422);
  leg("offshore", 37.8085, -122.45, -122.446);
  leg("offshoal", 37.809, -122.46, -122.457);
  leg("outside", 37.83, -122.41, -122.39);
  leg("reverse", 37.8267, -122.416, -122.43);
  leg("offshore_reverse", 37.8085, -122.446, -122.45);
  leg("offshoal_reverse", 37.809, -122.457, -122.46);
  leg("worker_offshore", 37.8085, -122.45, -122.446, 0, 2.5, true);
  leg("worker_obstruction", 37.8083455, -122.4545422, -122.4515422, 0, 2.5,
      true);
  Api::NavigationSafetyProfile route_profile{};
  route_profile.check_depth = true;
  route_profile.vessel_draft_m = 2;
  route_profile.under_keel_clearance_m = .5;
  Api::NavigationRouteSafetyResult route{};
  api.CheckNavigationRoute(route_profile,
                           {{37.815, -122.45},
                            {37.815, -122.43},
                            {37.8267, -122.43},
                            {37.8267, -122.416}},
                           &route);
  log << "route " << route.segments.size() << " " << route.complete << " "
      << route.safe << std::endl;

  // Read immutable masks concurrently. Match the earlier GUI verdict on
  // the same warm leg and keep the obstructed leg blocked.
  std::atomic<int> failures{0};
  std::vector<std::thread> readers;
  const auto begin = Clock::now();
  const bool stress = std::getenv("CHART_SAFETY_STRESS") != nullptr;
  std::atomic<long> checks{0};
  for (int i = 0; i < 8; ++i) {
    readers.emplace_back([&] {
      long j = 0;
      while (stress ? elapsed(begin) < 60000 : j < 25) {
        Api::NavigationRouteSafetyResult check{};
        double lat = (j % 2) ? 37.8083455 : 37.8095455;
        if (!api.CheckNavigationRoute(
                route_profile, {{lat, -122.4545422}, {lat, -122.4515422}},
                &check) ||
            !check.complete || check.safe != (j % 2 == 0))
          ++failures;
        ++j;
      }
      checks += j;
    });
  }
  for (auto& reader : readers) reader.join();
  log << "readers " << checks.load() << " " << elapsed(begin) << std::endl;
  log << "worker_failures " << failures.load() << std::endl;
  auto fallback = [&](const char* label, double lat, double from, double to,
                      bool allow) {
    for (bool depth : {true, false}) {
      Api::NavigationSafetyProfile profile{};
      profile.check_depth = depth;
      profile.minimum_charted_depth_m = 2.5;
      profile.allow_gshhs_fallback = allow;
      Api::NavigationRouteSafetyResult result{};
      api.CheckNavigationRoute(profile, {{lat, from}, {lat, to}}, &result);
      if (!result.segments.empty())
        log << label << " " << depth << " " << result.segments[0].status << " "
            << result.segments[0].used_fallback << " " << result.complete << " "
            << result.safe << std::endl;
    }
  };
  fallback("fallback", 37.83, -122.41, -122.39, true);
  fallback("disabled", 37.83, -125, -124.98, false);
  fallback("ocean", 37.83, -125, -124.98, true);
  fallback("coast", 36.5, -123, -121.5, true);
  fallback("reverse_coast", 36.5, -121.5, -123, true);
  log << "crossings "
      << PlugIn_GSHHS_CrossesLand(36.5, -123, 36.5, -121.5) << " "
      << PlugIn_GSHHS_CrossesLand(36.5, -121.5, 36.5, -123) << " "
      << PlugIn_GSHHS_CrossesLand(36, -122, 37.4, -122) << " "
      << PlugIn_GSHHS_CrossesLand(37.4, -122, 36, -122) << " "
      << PlugIn_GSHHS_CrossesLand(36.5, -125, 36.5, -124.9) << std::endl;
  Api::ChartSafetyProviderCallbacks callbacks{};
  callbacks.struct_size = sizeof(callbacks);
  callbacks.query = +[](void*, PlugInChartBase*,
                        const Api::ChartSafetyProviderRequest*,
                        Api::ChartSafetyProviderResult*) {
    return Api::kChartSafetyProviderUnsupported;
  };
  log << "provider "
      << api.RegisterChartSafetyProvider("ChartSafetyProbe", &callbacks) << " "
      << api.RegisterChartSafetyProvider("NoSuchPlugin", &callbacks) << " "
      << api.RegisterChartSafetyProvider("ChartSafetyProbe", nullptr) << std::endl;
  log << "done" << std::endl;
  // Synchronous Close can unload this test plugin inside its own timer.
  if (auto* window = wxTheApp->GetTopWindow())
    wxQueueEvent(window, new wxCloseEvent(wxEVT_CLOSE_WINDOW, window->GetId()));
}
int enc_round{0};
