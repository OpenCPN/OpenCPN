# Chart Safety follow-up investigation

Initial investigation only. See chart-safety-audit-5619.md for the subsequent fixes, measurements and open limits.

Local review against OpenCPN master 759a6c5e0, including the Jammy fix. The default changes and the experimental clearance refinement deserve separate review. Keep refinement disabled for routine use.

## Findings

- On a fresh US5OAKFG profile, the original code returned NoData on three successive deep-water checks, including retries after SENC generation. Chart database validity alone did not establish that the chart objects were ready. The candidate checks object readiness and active build tickets, returns PendingData while work is active and NoData on terminal failure, and avoids publishing incomplete tiles or caching transient failures. The grid format version changes to invalidate old evidence.
- Native ENC checks do not use the legacy shoreline checker. When the caller explicitly permits GSHHG fallback, a clear shoreline cannot establish required depth. Both the service and the route helper now return UnknownDepth for that case and retain reported hits. Forced fallback tests cover this. The live outside-coverage leg returned NoData with fallback unused in both modes, so it provides no live proof of the fallback branch.
- Cache keys distinguish thresholds and directions. Chart database, group and focus changes invalidate prior evidence. Workers and route checks recheck the chart context before accepting results. Synthetic tests cover changes during evaluation.
- Where the chart stack allows it, the native path prepares one ENC's geometry once per tile and rechecks selection at sample points. Mixed stacks retain the existing lookup path. Worker service can yield between rows and resume using completed samples. Opening charts, provider calls and I/O can still exceed a time budget.
- The fine route check preserves the first encountered hazard and reports other encountered grid hazard classes in the message. Across Alcatraz the forward check reported shallow water first and the reverse check reported land first. Both mentioned land and shallow water. A three-leg route completed and was rejected. This preserves the ABI and supplies neither a ranked worst hazard nor exact minimum clearance or depth.
- PR 4480 addresses shapefile basemap indexing. Its R-tree does not directly supply native ENC object or depth coverage. This work adds no indexing dependency.

## Linux results

104 targeted tests passed, comprising 55 service and navigation tests, 32 native tests and 17 certificate tests. The live probe used wxWidgets 3.2.12 and Xvfb. All eight changed production translation units also passed syntax checks with Jammy wxWidgets 3.0 headers. This leaves full Ubuntu, Windows and macOS builds unverified.

On the candidate, the first fresh check returned PendingData in 0.43 ms, then Safe in 33.94 ms after generation, then Safe in 0.11 ms. The original code with a prebuilt SENC took 649.47 ms for its first ready check and 0.08 ms warm. These individual call times exclude generation and retry delays. The initial profiles differed, so these are illustrative timings only. Worker-first requests recovered without restart. Eight readers made 200 checks without mismatch. With a 10 ms service budget the longest recorded service call took 15.67 ms. The budget is soft.

## How conservative is the grid?

The independent screen uses GDAL via Fiona, Shapely and pyproj in UTM 10N for these two California cells. It checks chart coverage and exclusions, depth-area coverage for a 2.5 m requirement and distances to selected chart features including land, shallow water, unsurveyed areas, wrecks, rocks, obstructions and shallow soundings. This is a comparison against the same source charts, with its own feature selection and geometric assumptions. It cannot certify navigability.

Each cell contributed 300 short east-west legs checked both ways at margins drawn from 0, 0.05 and 0.10 NM. Counts below include both directions.

| Cell | Edition / update | Screen clear | Original clear | Default clear | Experimental clear |
| --- | --- | ---: | ---: | ---: | ---: |
| US5OAKFG | 1 / 2 | 402 | 342 | 342 | 364 |
| US5OLMCB | 1 / 0 | 16 | 2 | 2 | 14 |
| Total | | 418 | 344 | 344 | 378 |

No run cleared a leg rejected by the screen. No direction reversal flipped a clear decision. Default decisions matched the original in all 1,200 checks, with 51 changes to the reported reason. A separate local CM93 replay preserved all 30 decisions with two reason changes and no independent reference.

The experimental option OCPN_CHART_SAFETY_NATIVE_REFINEMENT=1 allows a conservative grid block to be revisited using session geometry on eligible fine, depth-required native checks. It requires a single prepared cell, coverage of the padded corridor, adequate track depth coverage and no blocking feature in the conservative sub-leg envelopes. Ambiguous coverage or mixed charts retain the grid decision.

The named deep leg measured 614.4 m to land. Refinement cleared margins of 0.15, 0.20 and 0.25 NM and retained the 0.40 NM block. Two near-shore examples cleared in both directions. The 1.8 m shallow example remained blocked at 2.5 m and cleared at 1.5 m. Land and obstruction examples remained blocked.

The experimental change cleared 17 additional legs in both directions. Of 40 directed checks still blocked despite a clear screen, 22 reported margin, 11 shallow, four land and three NoData. Investigate those individually before relaxing any rule. Further qualification should cover overlapping cells, more orientations and regions, licensed providers, a live chart database swap, cancellation and sustained memory load, and an end-to-end Weather Routing run.

## Reproduce on Linux

Use a separate build with runtime data staged under its configured install prefix, including uidata, s57data, gshhs and filters. Install Xvfb and use a Python environment with Fiona, Shapely and pyproj for the independent screen. The run used versions 1.10.1, 2.2.0 and 3.8.0 respectively. Use a directory per cell containing its base file and updates. Current NOAA downloads may differ from the editions above. Each probe output directory must be new.

```sh
cmake -S . -B build -DOCPN_BUILD_TEST=ON
cmake --build build --target opencpn tests chart_safety_probe_pi
build/test/tests --gtest_filter='*ChartSafety*:*NavigationSafety*'
cell=/path/to/ENC_ROOT/US5OAKFG
out=$(mktemp -d)
python3 test/run_chart_safety_enc.py build "$cell" "$out/default"
python3 test/run_chart_safety_enc.py build "$cell" "$out/worker" --worker-first --short-budget
python3 test/run_chart_safety_enc.py build "$cell" "$out/refined" --refine
python3 test/chart_safety_enc_reference.py "$cell/US5OAKFG.000"
base="$cell/$(basename "$cell").000"
python3 test/chart_safety_enc_matrix.py "$base" > "$out/legs.txt"
python3 test/run_chart_safety_enc.py build "$cell" "$out/batch" --batch "$out/legs.txt" --refine
python3 test/chart_safety_enc_matrix.py "$base" "$out/batch/results.log"
```

Repeat the batch steps with a fresh output directory without --refine and for US5OLMCB. The named legs require US5OAKFG. To compare the original host, build 759a6c5e0 with the probe changes alone. The native and certificate fixture suites require separate builds from the main test executable.

## Public references

https://github.com/OpenCPN/OpenCPN/discussions/5619#discussioncomment-20375238

https://github.com/OpenCPN/OpenCPN/discussions/5619#discussioncomment-20375137

https://github.com/OpenCPN/OpenCPN/pull/5535#issuecomment-7669355944

https://github.com/OpenCPN/OpenCPN/pull/4480

https://charts.noaa.gov/ENCs/US5OAKFG.zip
