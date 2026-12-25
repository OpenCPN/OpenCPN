# Loaded-plugin context regression (Linux)

This creates three temporary routes sharing a waypoint and two marks through
the public plugin APIs,
then queries the actual host's pixel-to-position conversion and selection logic.
It does not inject selection flags or replace the host's route/waypoint classes.
The overlay callback queries both `HostApi121::GetContextAtPoint` and the
development API `HostApi123::GetContextAtPointEx`. It does not synthesize mouse
clicks or test menus.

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

The shared waypoint returns the first visible route when neither route is
active. Activating the second route makes the extended API return its GUID
for the same waypoint. Deactivating it restores the first route. Activating
the hidden route must leave that selection intact and its hidden endpoint
must still return chart context. A standalone mark on a leg has no route GUID.
Other checks cover a waypoint unique to each route, a
route segment, an isolated mark, empty chart, and invalid indices on API 1.23.
The legacy API returns the same object type and identifier for valid canvases.

GDB stops after the checks and reports the failure count. Require the
`CONTEXT_RESULT failures=0` line and 15 passing cases. GDB stops the test
application at this breakpoint. Use an isolated profile with no connected
navigation equipment because the probe activates a test route.
