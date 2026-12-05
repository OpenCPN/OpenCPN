# Loaded-plugin canvas-index regression (Linux)

Use a disposable portable installation/profile, not a live navigation profile.
This test deliberately calls the public API with invalid indices; the original
host can crash. No graphics driver changes or navigation devices are needed.

Build against the host's wxWidgets from the repository root:

```sh
c++ -std=c++17 -g -shared -fPIC -Iinclude test/canvas_index_plugin.cpp \
  $(wx-config --cxxflags --libs) -o libindexprobe_pi.so
```

Put the library under the portable installation's `plugins/lib/` and enable it:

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
[PlugIns/libindexprobe_pi.so]
bEnabled=1
```

Use a fresh profile containing no navigation objects or other plugins. Run:

```sh
INDEX_CASE=negative xvfb-run -a -s '-screen 0 1280x1024x24 -extension GLX' \
  gdb --batch -x test/canvas_index_plugin.gdb \
  --args /path/to/portable/opencpn -p -G -c /path/to/portable
```

Repeat with `INDEX_CASE=end` to query `GetCanvasCount()`. Repeat both cases with
`CanvasConfig=1` and an equivalent `[Canvas/CanvasConfig2]` section to test two
canvases. Verify the printed `INDEX_SETUP canvases` count in each case.

The loaded plugin waits for LateInit and a real overlay callback. It checks every
valid canvas returns chart context, then queries the selected invalid index and
checks for unknown context and an empty identifier. No array, pointer or canvas
object is replaced. GDB stops at completion and returns1 on a failed assertion,
0 on success. A crash or missing result is not a pass; inspect the signal/stack.
The debugger deliberately kills the application afterward, so this does not test
clean shutdown.

Linux wxGTK3.2.4 observed results: both original negative-index runs SIGSEGV after
the valid-index controls pass; all four fixed runs pass. The original end-index
runs happened to return unknown already, so they are boundary controls, not
additional reproduced crashes. The original/fixed API bodies were checked
against the PR and exercised in the same combined audit application. This is
API-hardening evidence using an intentionally invalid test-plugin call, not a
claim that a deployed plugin is affected or that #5432 is fixed. No native
Windows/macOS, zero-canvas lifecycle, null-canvas slot or hardware test is claimed.
