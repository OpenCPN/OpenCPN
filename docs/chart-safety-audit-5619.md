# Chart Safety follow-up audit

Local work on chart-safety/harden-5619 against 759a6c5e0. This supersedes the initial measurements in chart-safety-hardening-5619.md. No GitHub thread or PR update was made.

## Decision on the 40 directed checks

The original screen and 1,200 directed inputs were kept unchanged. The earlier experiment at edfa15028 cleared 378 of the 418 checks accepted by the screen. The new experiment cleared 412. Every prior clear remained clear. No new clear conflicted with the screen, and changing direction never flipped a clear decision. Default behavior still clears 344 and matches the original host on every pass or block decision in this matrix.

Each ID below represents two directions. All are US5OAKFG except L177 in US5OLMCB. The audit CSV preserves the original status, new status and independent distances in metres. A negative coverage surplus means the margin exceeds available chart coverage.

| IDs | Directed checks | Why the decision changed or stayed blocked |
| --- | ---: | --- |
| L064, L100, L203, L218, L299 | 10 | Adequate neighbouring depth bands now jointly cover the track. The proof cancels exactly shared edges in the same projection and preserves gaps. |
| L072 | 2 | The track crossed a tile boundary. Both tiles identified the same chart and its padded evidence covered the full leg. |
| L007, L031, L111, L113, L141, L147, L238, L249, L272, L275 | 20 | Adjacent bands simplified independently had different edges. Rebuilding without display simplification let the coverage proof succeed. |
| L177 | 2 | A rounded grid sample reported no chart. The actual leg was inside coverage by 118.28 m and the depth and hazard checks passed. |
| L017, L257 | 4 | Kept blocked. The requested 185.2 m corridor exceeds coverage by 157.23 m and 48.35 m respectively. The original screen checks coverage only along the track. |
| L222 | 2 | Kept blocked. The screen measured 0.62 m to the shallow boundary. A 1.8 m depth area intersects the guarded box for a 2.5 m requirement. The existing 0.00002 degree geometry guard remains in force. |

The last six still disagree with the original screen. Narrowing the guard or treating uncharted margins as clear would change the acceptance criteria. The geometry comparison cannot establish a safe passage.

Keep OCPN_CHART_SAFETY_NATIVE_REFINEMENT=1 opt-in. It selects a separately named full-detail SENC for native .000 charts for the entire process, including rendering, and a separate grid identity. The US5OAKFG SENC grew from 1,324,582 to 1,920,394 bytes. Session geometry stays out of persisted masks. Qualify rendering cost, overlapping cells, larger chart sets and non-horizontal legs before considering a default change.

## Live GSHHG fallback

The original live test straddled ENC coverage. It correctly continued to return NoData without fallback. A second test entirely beyond available vector coverage exposed a mask that consumed the no-chart result before the explicit fallback could run. The GUI path now checks the candidate list before allowing a pure no-chart mask through. Missing tiles, pending SENC work and known hazards remain guarded. Shoreline files must be available.

A coast crossing at 36.5 degrees latitude then reproduced a false clear. The legacy half-open traversal visited zero subcells when the coordinate multiplied by 16 was an integer and the axis was constant. The separate core fix checks both neighbours. With the installed crude shoreline file, direct horizontal and vertical crossings in both directions were detected, and a parallel offshore control stayed clear.

| Route probe | Depth requested | Land only |
| --- | --- | --- |
| Outside, fallback disabled | NoData | NoData |
| Partial coverage, allowed | NoData | NoData |
| Offshore, allowed | UnknownDepth, incomplete | Safe, fallback marked |
| Coast crossing either way, allowed | CrossesLand | CrossesLand |

This tests shoreline intersection. It provides no sounding or general point-in-land guarantee.

## GUI scheduling recommendation

Keep the cooperative budget in core. HostApi123 and the compatibility entry point both delegate to ServicePendingRequests. With a positive time budget, core reserves the turn for requested masks. It skips speculative neighbour masks, checks elapsed time between requests and yields before starting another cold grid after the deadline. Each grid key can be deferred once per request so eviction cannot repeatedly stall the same step. Completed grids remain reusable. An incomplete mask stays unpublished. Unlimited calls and explicit prewarming remain available. A synchronous chart open or provider query can still overrun the target. The local Weather Routing checkout (routing-1507) in ChartSafetyHost.cpp selects 16 requests / 50 ms when the host protects masks, as this host does, and 1 request / 1 ms for older hosts. WeatherRouting.cpp also has 250 ms retry paths. The 1 ms test is a stress case.

The candidate reuses one interrupted native tile's detached geometry on the GUI thread, rechecks selection and readiness, and builds experimental evidence after row completion. No chart or rule pointers survive the yield. The measurements below predate the demand-only scheduling change.

| Requested budget | Mode | Calls to drain | Median ms | Maximum ms |
| --- | --- | ---: | ---: | ---: |
| 1 ms | Earlier experimental build with repeated preparation | 42 | 13.91 | 18.71 |
| 1 ms | Current experiment | 31 | 1.42 | 15.83 |
| 1 ms | Current default | 30 | 1.18 | 8.96 |
| 50 ms | Current experiment | 2 | 35.76 | 50.35 |
| 50 ms | Current default | 2 | 33.66 | 52.84 |

A hard deadline would require splitting chart opening, provider calls and geometry preparation into resumable operations. Direct GUI queries also run outside the pending service. Keep the current API and document the limit as a target. Measure real routing UI latency before changing caller budgets.

## Same-leg and search regressions

A populated chart database can still have a missing or unfinished SENC. Preserve the priority of an ENC which fails to open in a mixed stack. Report the failure without caching a provisional point or falling through to a less detailed chart. Keep explicit unknown-danger evidence from a ready source so cooperative row retries make progress. The semantic grid identity changes to invalidate prior derived data.

The fresh-profile probe checks every reply for one identical deep-water leg. Only incomplete, unsafe PendingData replies may precede the first completed clear reply. Every subsequent reply for this fixture must remain clear. The worker search also checks a 0.4 NM margin with forced validation off. It must retain the margin rejection and a timed service call must never build more masks than it services. The 1 ms case exercises resumption without a wall-clock assertion.

## Validation scope

- Linux wxWidgets 3.2 host and 106 targeted tests passed, including shared depth bands, a narrow gap, incompatible projections and provider hit masks spanning 64-bit words.
- Eight concurrent readers alternated clear and obstructed warm legs for 60 seconds. All 1,819,216 checks matched. Two-second RSS samples during steady work were about 365 MiB. This tests hot reads, with no long-duration eviction or chart replacement stress.
- CM93 retained all 30 original decisions with two reason changes. Local S-63 and o-charts binaries loaded together and deactivated cleanly during a successful native NOAA probe. Provider registration, invalid ownership and unregistration behaved as expected. No encrypted chart queries were performed.
- Nine production files passed syntax checks against Jammy wxWidgets 3.0 headers. Clang also passed after allowing the existing overloaded-virtual warning and unused linker flag in syntax-only mode. Android NDK 26.1 and 28.2 produced ARMv7 and AArch64 objects for navigation_safety.cpp and a separate portable safety-header harness using API 24. Full Android, Windows, macOS and Ubuntu builds and runtime checks remain outstanding.

## Reproduction

Use the Linux build and data staging steps in chart-safety-hardening-5619.md. Reuse the same cell editions and update numbers. Each runner output path must be new. Run the first two commands on US5OAKFG. For the last three commands repeat with each cell, comparing against the earlier experiment's matching batch log.

```sh
out=$(mktemp -d)
cell=/path/to/ENC_ROOT/US5OAKFG
python3 test/run_chart_safety_enc.py build "$cell" "$out/normal"
python3 test/run_chart_safety_enc.py build "$cell" "$out/stress" --refine --worker-first --short-budget --stress
base="$cell/$(basename "$cell").000"
python3 test/chart_safety_enc_matrix.py "$base" > "$out/legs.txt"
python3 test/run_chart_safety_enc.py build "$cell" "$out/batch" --refine --batch "$out/legs.txt"
python3 test/chart_safety_enc_matrix.py --audit "$base" previous.log "$out/batch/results.log" > "$out/audit.csv"
```

Status codes in the audit are 0 clear, 1 land, 2 margin, 4 no data and 7 shallow.

## Public discussion

https://github.com/OpenCPN/OpenCPN/discussions/5619

https://github.com/OpenCPN/OpenCPN/pull/5535#issuecomment-7669355944
