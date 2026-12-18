#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the opt-in integration probe on Linux in a new directory and Xvfb."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import select

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path, help="configured OpenCPN build with test plugin")
parser.add_argument("cell", type=Path, help="directory containing just the ENC and its updates")
parser.add_argument("output", type=Path, help="new test directory")
parser.add_argument("--batch", type=Path)
parser.add_argument("--refine", action="store_true")
parser.add_argument("--worker-first", action="store_true")
parser.add_argument("--short-budget", action="store_true")
parser.add_argument("--stress", action="store_true", help="run eight readers for 60 s")
parser.add_argument("--xvfb", default="Xvfb")
args = parser.parse_args()
build, cell, root = (p.resolve() for p in (args.build, args.cell, args.output))
if not args.batch and not (cell / "US5OAKFG.000").is_file():
    parser.error("the named regression legs require US5OAKFG")
root.mkdir(parents=True, exist_ok=False)
profile = root / "profile"
profile.mkdir()
plugins = root / "plugins"
plugins.mkdir()
shutil.copy2(build / "test/libchart_safety_probe_pi.so", plugins)
config = (build / "include/config.h").read_text()
version = dict(re.findall(r'#define VERSION_(FULL|DATE) "([^"]+)"', config))
(profile / "opencpn.conf").write_text(
    "[Settings]\n"
    f"ConfigVersionString=Version {version['FULL']} Build {version['DATE']}\n"
    "NavMessageShown=1\nOpenGL=0\nDisableOpenGL=1\n"
    f"[ChartDirectories]\nChartDir1={cell}\n"
    "[PlugIns/libchart_safety_probe_pi.so]\nbEnabled=1\n"
)
env = os.environ.copy()
for key in ("WAYLAND_DISPLAY", "DBUS_SESSION_BUS_ADDRESS", "CHART_SAFETY_ENC_BATCH",
            "CHART_SAFETY_SHORT_BUDGET", "CHART_SAFETY_WORKER_FIRST", "CHART_SAFETY_STRESS"):
    env.pop(key, None)
log = root / "results.log"
env.update(HOME=str(root), XDG_CONFIG_HOME=str(root / "config"),
           XDG_CACHE_HOME=str(root / "cache"), XDG_DATA_HOME=str(root / "data"),
           GDK_BACKEND="x11", LIBGL_ALWAYS_SOFTWARE="1", OPENCPN_PLUGIN_DIRS=str(plugins),
           CHART_SAFETY_PROBE_OUTPUT=str(root / "startup.json"),
           CHART_SAFETY_ENC_LOG=str(log),
           OCPN_CHART_SAFETY_NATIVE_REFINEMENT="1" if args.refine else "0")
if args.batch:
    env["CHART_SAFETY_ENC_BATCH"] = str(args.batch.resolve(strict=True))
if args.worker_first:
    env["CHART_SAFETY_WORKER_FIRST"] = "1"
if args.stress:
    env["CHART_SAFETY_STRESS"] = "1"
if args.short_budget:
    env["CHART_SAFETY_SHORT_BUDGET"] = "1"
with (root / "process.log").open("w") as output:
    with subprocess.Popen([args.xvfb, "-displayfd", "1", "-screen", "0",
                           "1280x900x24", "-nolisten", "tcp"],
                          stdout=subprocess.PIPE, stderr=output, text=True) as x:
        try:
            if not select.select([x.stdout], [], [], 10)[0]:
                raise TimeoutError("Xvfb startup")
            display = x.stdout.readline().strip()
            if not display.isdecimal():
                raise RuntimeError("no private X display")
            env["DISPLAY"] = ":" + display
            subprocess.run([build / "opencpn", "--configdir", profile,
                            "--rebuild_chart_db", "--no_opengl"], cwd=root, env=env,
                           stdout=output, stderr=subprocess.STDOUT, timeout=120, check=True)
        finally:
            x.terminate()

lines = log.read_text().splitlines()
assert lines[-1] == "done"
if args.batch:
    assert len([line for line in lines if line.startswith("L")]) == len(
        args.batch.read_text().splitlines()) + 2
else:
    answers = {}
    for line in lines:
        cols = line.split()
        if len(cols) == 6 and not cols[0].startswith("#") and cols[0] != "crossings":
            answers[(cols[0], float(cols[1]))] = int(cols[2])
    # Follow every reply for the identical leg in one process. Checking
    # only the last one can hide an intervening stale NoData or false clear.
    deep = [row.split() for row in lines if row.startswith("deep ")]
    states = [(row[2], row[4], row[5]) for row in deep]
    pending, ready = ("9", "0", "0"), ("0", "1", "1")
    assert states and states[0] == pending and states[-1] == ready, states
    first_ready = states.index(ready)
    assert all(state == pending for state in states[:first_ready]), states
    assert all(state == ready for state in states[first_ready:]), states
    search = [int(row.split()[1]) for row in lines if row.startswith("search ")]
    assert len(search) >= 2 and search[-1] == 2, search
    assert all(status == 9 for status in search[:-1]), search
    demand = [row.split()[1:] for row in lines if row.startswith("demand ")]
    assert len(demand) == len(search) - 1
    for serviced, built, failed in demand:
        assert int(built) <= int(serviced) and int(failed) == 0, demand
    for name, status in {"deep": 0, "worker": 0, "island": 7, "land": 1,
                         "shallow": 7, "shoal_draft": 0, "obstruction": 7,
                         "north": 0, "outside": 4, "worker_obstruction": 7,
                         "worker_offshore": 0 if args.refine else 1,
                         "offshore": 0 if args.refine else 1,
                         "offshoal": 0 if args.refine else 7}.items():
        assert answers[name, 0] == status, name
    for margin in (0, .1, .15, .2, .25, .4):
        expected = 0 if margin <= (.25 if args.refine else .1) else 2
        assert answers["margin", margin] == expected, margin
    assert "route 3 1 0" in lines
    assert "worker_failures 0" in lines
    assert "provider 1 0 1" in lines
    assert "crossings 1 1 1 1 0" in lines
    for depth in (0, 1):
        assert f"disabled {depth} 4 0 0 0" in lines
        assert f"fallback {depth} 4 0 0 0" in lines
        for name in ("coast", "reverse_coast"):
            assert f"{name} {depth} 1 1 1 0" in lines
    assert "ocean 1 8 1 0 0" in lines
    assert "ocean 0 0 1 1 1" in lines
    readers = next(row.split() for row in lines if row.startswith("readers "))
    assert int(readers[1]) >= 200
    if args.stress:
        assert float(readers[2]) >= 60000
    assert any(line.startswith("# island ") and "land" in line and "shallow" in line
               for line in lines)
print(log)
