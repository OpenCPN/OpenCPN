#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check an ELF host against the optional Chart Safety names in a WR plugin."""
import argparse
from pathlib import Path
import re
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host", type=Path)
parser.add_argument("plugin", type=Path)
args = parser.parse_args()
# These functions are resolved by name at runtime and won't be in the
# plugin's list of undefined symbols. Also test a live host for semantics.
required = set(re.findall(rb"PlugIn_\w*SegmentSafety\w*", args.plugin.read_bytes()))
if b"PlugIn_CheckSegmentSafety" not in required:
    parser.error("plugin does not advertise the optional Chart Safety API")
symbols = subprocess.check_output(["nm", "-D", "--defined-only", args.host])
exports = {line.split()[-1] for line in symbols.splitlines() if line.strip()}
missing = required - exports
if missing:
    parser.error("missing exports " + ", ".join(s.decode() for s in sorted(missing)))
print(f"{args.host} exports all {len(required)} Chart Safety names used by {args.plugin.name}")
