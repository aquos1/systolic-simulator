# Codebase Concerns

**Analysis Date:** 2026-12-23

**Basis:** All files in `include/`, `src/`, `tests/`, plus `CMakeLists.txt` and `DESIGN.md`. A fresh CMake build emits no warnings or errors and `sim_tests` passes. Items marked "Reproduced" were confirmed by running the code.

**Fix first (before or alongside the tick loop):**
1. Golden check passes on NaN or empty `C` (`src/check.cpp`).
2. `DESIGN.md` tick order lets `--no-double-buffer` overlap DMA with compute.
3. Absolute tolerance fails correct results when summation order differs at n >= 128.

## Tech Debt

**Tick loop is not implemented:**
- Issue: `src/main.cpp` builds matrices and state, asserts invariants once, prints `Tick loop:      not implemented yet`, and returns exit code 0. No DMA, dispatch, MAC, stall accounting, C writeback, golden check, report, or trace output runs.
- Files: `src/main.cpp` (lines 22-36)
- Impact: Neither v1 question in `DESIGN.md` is answerable. `--trace` creates no file. A script sees success.
- Fix approach: Add the loop as a library unit (`include/sim/sim.hpp`, `src/sim.cpp`, listed in `sim_lib` in `CMakeLists.txt`) returning `SimResult`. Keep `src/main.cpp` to parse, run, report, write trace. Return non-zero when the golden check fails.

**Scaffolding with no production caller:**
- Issue: `print_report`, `check_against_reference`, `check_finished_invariants`, `TraceWriter`, `SimResult`, `ScheduleCursor::next_prefetch`, `ScheduleCursor::next_compute`, `kMacCycles`, and `kDrainCycles` are unused by the executable.
- Files: `include/sim/types.hpp`, `src/report.cpp`, `src/check.cpp`, `src/invariants.cpp`, `src/trace.cpp`
- Impact: These pieces are untested as a whole; interface mismatches surface only at integration.
- Fix approach: Wire each into the tick loop. Do not add parallel replacements.

**Design doc and types differ on drain:**
- Issue: `include/sim/types.hpp` has `SystolicGrid::draining` and `drain_remaining`, and `src/invariants.cpp` treats `busy || draining` as active. `DESIGN.md` structs and tick order have no drain state.
- Files: `DESIGN.md`, `include/sim/types.hpp` (lines 43-52), `src/invariants.cpp` (line 61)
- Impact: A loop written strictly from `DESIGN.md` adds drain cycles without advancing ticks, which breaks `total == mac + drain + stalls`. A drain tick with `busy == false` can also fall into a stall bucket.
- Fix approach: Make drain a distinct branch of step 4 that consumes one tick per `drain_remaining`. Block dispatch while `draining`. Update `DESIGN.md`.

**Repository hygiene:**
- Issue: No commits, no `.gitignore`, no `README`, no CI, no formatter or linter config. `build/` (binaries, `CMakeCache.txt` with machine paths) shows as untracked.
- Files: repository root, `build/`
- Impact: `git add .` commits build output. There is no baseline to diff against.
- Fix approach: Add `.gitignore` with `build/` and `out.json`, then make the initial commit.

## Known Bugs

**Golden check passes on NaN output (Reproduced):**
- Symptoms: An all-NaN `C` returns `pass=true`, `max_abs_err=0`. `err > result.max_abs_err` is false for NaN, so NaN errors are dropped.
- Files: `src/check.cpp` (lines 18-25)
- Trigger: Any NaN element in `C`.
- Workaround: None.
- Fix: Fail immediately when `!std::isfinite(err)`. Add a test in `tests/test_check.cpp`.

**Golden check trusts `data.size()` (empty-data case reproduced):**
- Symptoms: A `C` with correct `rows`/`cols` and empty `data` returns `pass=true`. A `C.data` longer than `rows * cols` reads past the end of `golden.data`.
- Files: `src/check.cpp` (lines 13-24), `include/sim/types.hpp` (`Matrix`), `src/state.cpp` (lines 16-21, same omission for A and B)
- Trigger: A hand-built or corrupted `Matrix`.
- Workaround: Construct matrices only with `make_matrix`.
- Fix: Require `data.size() == rows * cols` in `check_against_reference` and `make_state`.

**Integer flags truncate silently (Reproduced):**
- Symptoms: `--m 4294967360` runs as `m=64`. `--m 99999999999999999999` reports "m, k, and n must be positive".
- Files: `src/config.cpp` (lines 10-21)
- Trigger: A value outside `int` range.
- Workaround: None.
- Fix: Check `errno == ERANGE` and `INT_MIN <= value <= INT_MAX` before the cast.

**`--abs-tol nan` and `inf` are accepted (`nan` reproduced):**
- Symptoms: `nan` makes every golden check FAIL; `inf` makes any finite error PASS.
- Files: `src/config.cpp` (lines 21-34, 55-57)
- Trigger: `--abs-tol nan` or `--abs-tol inf`.
- Workaround: Pass finite values.
- Fix: Reject `!std::isfinite(config.abs_tol)` in `validate_config`.

**Signed overflow on large bandwidth or latency (Reproduced, UBSan):**
- Symptoms: `--dram-bw 2147483647` passes validation and `kTileBytes + bw - 1` overflows, giving 0 transfer ticks. A large `dram_latency` overflows the sum in `dma_ticks`.
- Files: `include/sim/types.hpp` (lines 105-112), `src/config.cpp` (lines 48-53)
- Trigger: Values near `INT_MAX`.
- Workaround: Use realistic values.
- Fix: Compute in `int64_t` or set upper bounds in `validate_config`.

**Tile count overflows `int` (Reproduced, UBSan):**
- Symptoms: `m = k = n = 10328` passes validation and `tile_count` returns a negative number.
- Files: `src/tiles.cpp` (lines 26-28, 30-33), `include/sim/types.hpp` (`ScheduleCursor`)
- Trigger: `(m/8) * (k/8) * (n/8) > INT_MAX`.
- Workaround: Keep dimensions small.
- Fix: Cap dimensions in `validate_config`, or use `int64_t` for tile counts and indices.

**Spec defect: single-buffer mode prefetches during compute:**
- Symptoms: Step 2 (prefetch) runs before step 3 (dispatch). On the tick a DMA completes, `grid.busy` is still false, so the second EMPTY bank starts loading and the first bank dispatches in the same tick.
- Files: `DESIGN.md` (lines 91-93)
- Trigger: Implementing the tick order literally with `--no-double-buffer`.
- Workaround: None; the code for this loop does not exist.
- Fix: In single-buffer mode, prefetch only when both banks are EMPTY and `!grid.busy && !grid.draining`. Test that no DMA tick coincides with a MAC tick when double buffering is off.

**Spec gap: bank release for non-final `k_tile`:**
- Symptoms: Step 4 ties `grid.busy = false` and the bank's return to EMPTY to the last-`k_tile` clause. Other `k_tile`s have no stated release, so a literal implementation deadlocks.
- Files: `DESIGN.md` (line 95)
- Trigger: `k > 8`.
- Fix: Release the bank after every `k_tile`; drain and reset `acc` only after the last one.

## Security Considerations

**Local CLI input handling:**
- Risk: Low. The program has no network, authentication, or secrets. Large dimensions can exhaust memory or CPU; the overflows above are undefined behavior.
- Files: `src/config.cpp`, `src/matrix.cpp`
- Current mitigation: Positivity and multiple-of-8 checks; `try`/`catch` in `src/main.cpp`.
- Recommendations: Add upper bounds on `m`, `k`, `n`, latency, and bandwidth.

**Trace output path:**
- Risk: `--trace` overwrites any file the user can write. `write_file` checks only the open, so a failed or partial write (disk full) goes unreported.
- Files: `src/trace.cpp` (lines 132-138)
- Current mitigation: Throws when the file cannot be opened.
- Recommendations: Flush and check `file.good()` after writing; throw on failure.

**JSON escaping is partial:**
- Risk: Tabs, carriage returns, and other control characters produce invalid JSON.
- Files: `src/trace.cpp` (lines 22-43)
- Current mitigation: Event names come from code, not user input.
- Recommendations: Escape all bytes below `0x20` as `\u00XX`.

## Performance Bottlenecks

**Trace growth and serialization:**
- Problem: Each `TraceEvent` owns three `std::string`s, and `to_json` builds the whole document in memory, then copies it out. `DESIGN.md` step 6 says to record spans/counters per cycle.
- Files: `include/sim/trace.hpp`, `src/trace.cpp` (lines 105-130)
- Cause: One event per cycle scales with total cycles (millions at 512x512x512).
- Improvement path: Emit one `X` event per contiguous interval; stream to the file if traces grow large.

**Naive reference multiply:**
- Problem: `reference_matmul` is O(m·k·n) with a column-stride walk of `B`, and runs on every golden check.
- Files: `src/matrix.cpp` (lines 43-58)
- Cause: Deliberate simplicity as the oracle.
- Improvement path: Leave the oracle simple. Cap problem size, or switch to i-p-j loop order if it dominates, preserving per-element ascending-`p` summation.

## Fragile Areas

**Floating-point golden comparison (Reproduced):**
- Files: `src/check.cpp`, `src/matrix.cpp` (lines 28-58), `include/sim/types.hpp` (`abs_tol`)
- Why fragile: Comparison is absolute (`1e-3`) on `float`. Summing each 8-wide `k` partial separately and then adding gives max error 0.0000 at n=64 (PASS), 0.0020 at n=128, 0.078 at n=256, and 0.69 at n=512 (all FAIL). The default 64 size is exact, so it hides ordering differences.
- Safe modification: In the tick loop, accumulate directly into `acc` one product at a time (`acc[i] += a * b`) with `k_tile` ascending, matching `reference_matmul` order. Compiler FMA contraction can still differ between kernels of different shape. For a different order, use a relative-plus-absolute tolerance.
- Test coverage: No test compares a tiled product with the reference at any size.

**Unchecked indexing:**
- Files: `src/matrix.cpp` (lines 18-26), `src/tiles.cpp` (lines 35-81)
- Why fragile: `matrix_at`, `extract_a_tile`, `extract_b_tile`, and `write_c_tile` do not bounds-check coordinates. `tile_from_index` divides by zero on a zero-sized shape.
- Safe modification: Obtain `TileCoord` only from `tile_from_index` with indices in `[0, total_tiles)`. Add debug asserts in these functions.
- Test coverage: One in-range tile (index 5) in `tests/test_tiles.cpp`.

**Invariant checker:**
- Files: `src/invariants.cpp`
- Why fragile: `assert(result.ok && result.error.c_str())` (line 105) never prints the error text, and the whole check compiles out under `NDEBUG`. A bank left in LOADING with `dma.busy == false` is not detected. `check_finished_invariants` does not require idle DMA/grid, EMPTY banks, or `completed_dma_transfers == total_tiles`. The `target_buf_id != active_buf_id` branch (lines 71-74) is unreachable after the earlier state checks.
- Safe modification: Print `result.error` to `std::cerr` before aborting. Add the end-state checks.
- Test coverage: `tests/test_invariants.cpp` asserts only `!ok`, never which rule fired. Its third case fails on the same rule as the second.

**Stall classification:**
- Files: `DESIGN.md` (lines 94-97)
- Why fragile: Because prefetch and dispatch precede classification, a non-busy grid with idle DMA and unfinished work is unreachable, so `stall_sram_full` stays 0 apart from termination handling.
- Safe modification: Define the meaning of each bucket and the termination tick before coding; decide `done` before counting a cycle.
- Test coverage: None.

**Trace time units:**
- Files: `src/trace.cpp` (lines 105-130)
- Why fragile: Chrome trace `ts`/`dur` are microseconds; `displayTimeUnit: "ns"` does not rescale them. One cycle displays as 1 µs.
- Safe modification: Keep integer cycle values and document "1 µs = 1 cycle".
- Test coverage: `tests/test_trace.cpp` does substring checks only; JSON validity is unverified.

## Scaling Limits

**Matrix dimensions:**
- Current capacity: Default 64x64x64 (512 tile transfers).
- Limit: Default golden tolerance is order-sensitive from n=128; `int` tile count overflows at about 10328 cubed.
- Scaling path: Matching summation order, validated dimension caps, `int64_t` counts.

**Grid and bank geometry:**
- Current capacity: 8x8 grid, 2 banks, fixed `kMacCycles = 8` with no array skew/fill latency.
- Limit: "8x8" and "64" are also hardcoded in messages (`src/config.cpp`, `src/report.cpp`, `src/tiles.cpp`).
- Scaling path: Derive strings from `kTileDim`. Treat cycle counts as idealized.

## Dependencies at Risk

Not detected. The project uses only the C++17 standard library and CMake.

## Missing Critical Features

**Simulation engine:**
- Problem: No tick loop, scheduler, DMA model, MAC kernel, or drain handling.
- Blocks: Cycle breakdown, golden check on simulated `C`, trace file, double-buffer comparison.

**Build safety options:**
- Problem: No default `CMAKE_BUILD_TYPE`, no sanitizer option, no `-Werror`.
- Blocks: Automatic detection of the overflow and indexing defects above.

## Test Coverage Gaps

**Cycle accounting and determinism:**
- What's not tested: Accounting identity, byte totals, byte-identical repeat runs, double vs single buffer behavior (all listed in `DESIGN.md` invariants).
- Files: `tests/`, `src/invariants.cpp`
- Risk: Wrong cycle attribution passes unnoticed.
- Priority: High

**Golden check edge cases:**
- What's not tested: NaN, inf, size mismatch, tiled-vs-reference at n >= 128.
- Files: `tests/test_check.cpp`
- Risk: False PASS or false FAIL.
- Priority: High

**CLI, report, and error paths:**
- What's not tested: `src/main.cpp`, `print_report`, out-of-range integers, missing flag values, `--help`, `make_state` throws, `write_file`.
- Files: `tests/test_config.cpp`, `src/report.cpp`, `src/state.cpp`, `src/trace.cpp`
- Risk: Stdout contract and input validation drift.
- Priority: Medium

---

*Concerns audit: 2026-12-23*
