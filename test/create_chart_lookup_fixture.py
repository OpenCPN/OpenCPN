# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate a synthetic full chart-database update workload (requires Pillow).

Usage: python3 test/create_chart_lookup_fixture.py NEW_DIRECTORY 10000
Use only in a disposable OpenCPN profile. These are test tiles, not navigation
charts. Add NEW_DIRECTORY as a chart directory and perform a full rebuild.
There are COUNT+4 files, with COUNT+3 distinct basenames: case-sensitive and
UTF-8 names plus a repeated basename in a nested directory.
"""
from pathlib import Path
import io
import shutil
import sqlite3
import sys

from PIL import Image

path = Path(sys.argv[1])
count = int(sys.argv[2])
if count < 1:
    raise ValueError("COUNT must be positive")
path.mkdir(parents=True)  # Refuse to overwrite an existing directory.
image = io.BytesIO()
Image.new("RGB", (256, 256), (80, 120, 150)).save(image, format="PNG")
seed = path / "chart-00000.mbtiles"
with sqlite3.connect(seed) as database:
    database.execute("CREATE TABLE metadata (name TEXT, value TEXT)")
    database.executemany("INSERT INTO metadata VALUES (?,?)", [
        ("name", "Synthetic test chart"), ("format", "png"),
        ("type", "baselayer"), ("version", "1.1"),
        ("bounds", "-180,-85,180,85"), ("minzoom", "0"), ("maxzoom", "0")])
    database.execute("CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, "
                     "tile_row INTEGER, tile_data BLOB)")
    database.execute("INSERT INTO tiles VALUES (0,0,0,?)", (image.getvalue(),))
for index in range(1, count):
    shutil.copy2(seed, path / ("chart-%05d.mbtiles" % index))
for name in ("Chart.mbtiles", "chart.mbtiles", "côte.mbtiles"):
    shutil.copy2(seed, path / name)
(path / "nested").mkdir()
shutil.copy2(seed, path / "nested/chart-00000.mbtiles")
print(count + 4, "files;", count + 3, "distinct basenames")
