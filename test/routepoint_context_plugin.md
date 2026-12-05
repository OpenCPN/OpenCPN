# Loaded-plugin context regression (Linux)

This creates a temporary route and isolated mark through the public plugin APIs,
then queries the actual host's pixel-to-position conversion and selection logic.
It does not inject selection flags or replace the host's route/waypoint classes.
It calls the reported `HostApi121::GetContextAtPoint` API from the overlay callback;
it does not synthesize mouse clicks or test menus.

Use a disposable OpenCPN **portable installation/profile**, not a live navigation
profile. Build the plugin against the same wxWidgets as the host, from the source
root:

```sh
c++ -std=c++17 -g -shared -fPIC -Iinclude test/routepoint_context_plugin.cpp \
  $(wx-config --cxxflags --libs) -o libcontextprobe_pi.so
```

Put the resulting file in the portable installation's `plugins/lib/` directory.
Use these profile settings (no other plugins, route/waypoint data or input devices):

```ini
[Settings]
NavMessageShown=1
OpenGL=0
[Canvas]
CanvasConfig=0
[Canvas/CanvasConfig1]
canvasVPLatLon="50.8, -1.1"
canvasVPScale=0.02
canvasShowTides=0
[PlugIns/libcontextprobe_pi.so]
bEnabled=1
```

Run the portable executable with GDB, using Xvfb if no display is available:

```sh
xvfb-run -a -s '-screen 0 1280x1024x24 -extension GLX' \
  gdb --batch -x test/routepoint_context_plugin.gdb \
  --args /path/to/portable/opencpn -p -G -c /path/to/portable
```

The plugin waits for `LateInit`, creates a route and mark, and tests five points
inside the actual viewport. On the original host, both route endpoints fail
(type2/routeGUID instead of type1/waypointGUID); the route-segment, standalone-mark
and empty-chart controls pass. The fixed host passes all five. GDB stops after the
checks and exits1 for a nonzero failure count,0 for success. It kills the test
application at this breakpoint; this is not a clean-shutdown test. A missing
result/timeout is a test setup failure, not a pass. Do not install this test plugin
in a real navigation profile.

Validation used Linux wxGTK3.2.4, software rendering and the combined audit host,
with the exact original/fixed context-function bodies checked against the PR.
It did not validate native Windows/macOS, hardware, AIS selection, track
selection, or returning both route and point GUIDs (the last is a separate API
request).
