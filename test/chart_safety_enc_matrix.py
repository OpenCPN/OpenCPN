# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate repeatable US5OAKFG/US5OLMCB probe inputs, or check clear results.

Usage: chart_safety_enc_matrix.py CELL.000 [probe.log ...]
Uses Fiona/GDAL, Shapely 2.1+ and pyproj. Distances use UTM zone 10N.
This is an independent screen for feature conflicts, not an ENC validator.
"""
import csv
import random
import sys
from collections import Counter
from pathlib import Path

import fiona
from pyproj import Transformer
from shapely import STRtree, transform, union_all
from shapely.geometry import LineString, shape

# Preserve the original track-only comparison when adding diagnostics.
audit = "--audit" in sys.argv
if audit:
    sys.argv.remove("--audit")
    if len(sys.argv) != 4:
        sys.exit("usage: --audit CELL.000 previous.log candidate.log")
cell = Path(sys.argv[1])
project = Transformer.from_crs(4326, 32610, always_xy=True).transform
layers = fiona.listlayers(cell)


def features(layer):
    if layer not in layers:
        return
    with fiona.open(cell, layer=layer, allow_unsupported_drivers=True) as records:
        for f in records:
            yield transform(shape(f.geometry), project, interleaved=False,
                            include_z=layer == "SOUNDG"), f.properties


with fiona.open(cell, layer="M_COVR", allow_unsupported_drivers=True) as source:
    west, south, east, north = source.bounds
rng = random.Random(5619)
legs = {}
for i in range(300):
    lat = rng.uniform(south, north)
    x = rng.uniform(west, east - .004)
    y = x + rng.uniform(.001, .004)
    for direction in range(2):
        name = f"L{i:03}_{direction}"
        legs[name] = (lat, x, y, [0, .05, .1][i % 3])
        x, y = y, x
if len(sys.argv) == 2:
    for key, values in legs.items():
        print(key, *values)
    sys.exit()

coverage = union_all([g for g, p in features("M_COVR") if p["CATCOV"] == 1])
excluded = union_all([g for g, p in features("M_COVR") if p["CATCOV"] != 1])
coverage = coverage.difference(excluded)
depths = [item for layer in ["DEPARE", "DRGARE"] for item in features(layer)]
deep = union_all([g for g, p in depths if (p["DRVAL1"] or 0) >= 2.5])
hazards = [g for g, p in depths if (p["DRVAL1"] or 0) < 2.5]
hazards.extend(g for layer in ["LNDARE", "UNSARE"] for g, _ in features(layer))
hazards.extend(g for layer in ["OBSTRN", "WRECKS", "UWTROC"]
               for g, p in features(layer) if (p["VALSOU"] or 0) < 2.5)
hazards.extend(pt for g, _ in features("SOUNDG") for pt in g.geoms if pt.z < 2.5)
index = STRtree(hazards)
failed = False
if audit:
    writer = csv.writer(sys.stdout)
    writer.writerow(["cell", "leg", "lat", "from", "to", "margin_nm",
                     "hazard_surplus_m", "coverage_surplus_m", "deep_edge_m",
                     "previous_status", "candidate_status"])
    previous = None
for path in sys.argv[2:]:
    status = {}
    for row in Path(path).read_text().splitlines():
        fields = row.split()
        if fields and fields[0] in legs:
            status[fields[0]] = int(fields[2])
    assert len(status) == len(legs)
    if audit and previous is None:
        previous = status
        continue
    conflicts = []
    clear = []
    for name, result in status.items():
        lat, x, y, margin = legs[name]
        line = LineString([project(lon, lat) for lon in (x, y)])
        distance = line.distance(hazards[index.nearest(line)])
        good = (coverage.covers(line) and deep.covers(line)
                and distance > margin * 1852)
        if good:
            clear.append(name)
            if audit and previous[name] != 0:
                writer.writerow([cell.stem, name, lat, x, y, margin,
                                 round(distance - margin * 1852, 2),
                                 round(line.distance(coverage.boundary) - margin * 1852, 2),
                                 round(line.distance(deep.boundary), 2),
                                 previous[name], result])
        if result == 0 and not good:
            conflicts.append((name, round(distance, 2), coverage.covers(line),
                              deep.covers(line)))
    flips = sum((status[f"L{i:03}_0"] == 0) != (status[f"L{i:03}_1"] == 0)
                for i in range(300))
    remaining = Counter(status[name] for name in clear if status[name] != 0)
    print(path, Counter(status.values()), "reference clear", len(clear),
          "disputed clear", len(conflicts), conflicts[:10],
          "direction mismatches", flips, "remaining blocks", remaining,
          file=sys.stderr if audit else sys.stdout)
    failed |= bool(conflicts or flips)
if failed:
    sys.exit("review reported clearances or direction changes")
