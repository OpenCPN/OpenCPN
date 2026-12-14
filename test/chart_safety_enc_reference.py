# SPDX-License-Identifier: GPL-2.0-or-later
"""Measure the US5OAKFG probe legs independently using GDAL and UTM 10N."""
import sys
import fiona
from pyproj import Transformer
from shapely.geometry import LineString, shape
from shapely import transform

project = Transformer.from_crs(4326, 32610, always_xy=True).transform


def features(layer):
    with fiona.open(sys.argv[1], layer=layer, allow_unsupported_drivers=True) as src:
        for record in src:
            yield transform(shape(record.geometry), project, interleaved=False), record.properties


land = [g for g, _ in features("LNDARE")]
shoals = [g for g, p in features("DEPARE") if (p["DRVAL1"] or 0) < 2.5]
dangers = [g for g, p in features("OBSTRN") if (p["VALSOU"] or 0) < 2.5]
print("leg,land_m,shallow_area_m,obstruction_m")
for name, lat, start, end in [
    ("deep", 37.815, -122.45, -122.43),
    ("island", 37.8267, -122.43, -122.416),
    ("shallow", 37.86, -122.474, -122.471),
    ("obstruction", 37.8083455, -122.4545422, -122.4515422),
    ("north", 37.8095455, -122.4545422, -122.4515422),
    ("offshore", 37.8085, -122.45, -122.446),
    ("offshoal", 37.809, -122.46, -122.457),
]:
    leg = LineString([project(lon, lat) for lon in (start, end)])
    print(name, *(round(min(map(leg.distance, layer)), 1)
                  for layer in (land, shoals, dangers)), sep=",")
