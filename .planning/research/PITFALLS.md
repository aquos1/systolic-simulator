# Pitfalls Research

**Domain:** Cycle-approximate NPU systolic matmul simulator (C++17, tick loop, DMA, double-buffered SRAM, Perfetto trace)
**Researched:** 2026-12-23
**Confidence:** HIGH for repo-specific and measured pitfalls. MEDIUM for Perfetto behavior (read from source, not run). LOW for claims about other NPU simulators (web search was unavailable).

**How the numbers were obtained:** a throwaway Python timing model of the `DESIGN.md` tick order (not the C++ loop, which does not exist yet) and small C++ programs linked against `src/matrix.cpp` (Apple clang 16, arm64).

**Phase labels used below** (suggested; rename to match the roadmap):

| Label | Scope |
|-------|-------|
| P1 | Pre-loop: lock cycle semantics in `DESIGN.md`, fix golden check and config validation |
| P2 | Tick loop: DMA, banks, dispatch, MAC, drain |
| P3 | Verification: cycle oracles, golden, determinism, config matrix |
| P4 | Perfetto trace and stdout report |
| P5 | Demo walkthrough |

## Critical Pitfalls

### Pitfall 1: Data path disconnected from the timing model

**What goes wrong:**
The MAC step reads `dram.a` / `dram.b` (or calls `reference_matmul`) instead of the bank's `a_tile` / `b_tile`. `C` is always right, so the golden check says nothing about DMA, banks, or dispatch. A bank can be read before it is loaded or after it is released and the run still passes.

**Why it happens:**
Timing and function get written as two separate pieces. The DRAM matrices are in scope, so reading them is the shortest code. Copying tile data at DMA issue has a milder form of the same effect: reading a `LOADING` bank gives correct values.

**How to avoid:**
- MAC reads only `banks[grid.active_buf_id].a_tile` / `b_tile`.
- Call `extract_a_tile` / `extract_b_tile` when the DMA **completes**, not when it starts.
- Poison bank tiles with NaN at DMA issue and at release. This works only after the NaN golden fix (Pitfall 7).

**Warning signs:**
`matrix_at(state.dram.a, ...)` appears in the MAC code. Deliberately skipping the DMA copy still gives `PASS`.

**Phase to address:** P1 (NaN fix), then P2.

---

### Pitfall 2: `--no-double-buffer` is a silent no-op

**What goes wrong:**
Following `DESIGN.md` literally, single-buffer mode gives **exactly the same result as double-buffer mode**: 14352 total cycles both ways at 64x64x64, with 4088 ticks of DMA/MAC overlap. The headline experiment shows no difference.

**Why it happens:**
Prefetch (step 2) runs before dispatch (step 3). On the tick a DMA completes, `grid.busy` is still false, so the other `EMPTY` bank starts loading and then the grid dispatches in the same tick.

**How to avoid:**
In single-buffer mode, issue a DMA only when **all banks are `EMPTY`** and `!grid.busy && !grid.draining`. Update the `DESIGN.md` tick order text. Add a runtime check: `!double_buffer` implies never `dma.busy && (grid.busy || grid.draining)`. `check_tick_invariants` does not check this today; it only compares bank ids.

**Warning signs:**
ON and OFF totals are equal. MAC and DMA spans overlap in the OFF trace.

**Phase to address:** P1 (spec), P2 (code), P3 (test).

---

### Pitfall 3: Bank and drain lifecycle written inconsistently

**What goes wrong:**
Three related failures:
- **Deadlock.** `DESIGN.md` step 4 releases the bank only in the last-`k_tile` clause. Any `k > 8` then hangs (reproduced in the timing model: `stall_sram_full` grows forever).
- **Invariant abort.** `src/invariants.cpp` requires the active bank to stay `COMPUTING` while `grid.draining`. Releasing the bank at MAC end, as `DESIGN.md` implies, fails that check.
- **Clobbered `acc`.** Dispatch guarded by `!grid.busy` alone starts the next output tile during drain.

**Why it happens:**
`types.hpp` has `draining` / `drain_remaining`, but `DESIGN.md` has no drain state. The loop gets written from the doc and checked against the code.

**How to avoid:**
Write this state table into `DESIGN.md` before coding:

| Event | Grid | Bank | `acc` |
|-------|------|------|-------|
| MAC ends, not last `k_tile` | `busy=false` | `EMPTY` | keep |
| MAC ends, last `k_tile` | `busy=false`, `draining=true` | stays `COMPUTING` | keep |
| Last drain tick | `draining=false` | `EMPTY` | write via `write_c_tile`, then zero |

Dispatch requires `!busy && !draining`. Holding the bank through drain matches the existing checker. Add a max-tick watchdog that throws, for example `total_tiles * (dma_ticks + kMacCycles) + output_tiles * kDrainCycles + margin`.

**Warning signs:**
8x8x8 passes but 8x16x8 hangs or aborts. The second output tile is wrong while the first is right.

**Phase to address:** P1 (table), P2 (code).

---

### Pitfall 4: Dispatch takes "any READY bank"

**What goes wrong:**
With two `READY` banks, picking the first one dispatches tiles out of schedule order. The default config never exposes this. In the timing model it appears only when DRAM is fast, the bank is released at MAC end, and `k/8` is odd (`k=8, 24, 40`: 63 to 126 out-of-order dispatches; `k=64`: zero, by parity luck). The golden check can still pass, because each output tile still receives all its `k_tile`s and small sizes sum exactly.

**Why it happens:**
At default latency the grid waits on DRAM, so at most one bank is ever `READY`.

**How to avoid:**
Dispatch only the bank whose `tile` equals `tile_from_index(schedule.next_compute, shape)`. Assert it. Advance `next_compute` only on dispatch and `next_prefetch` only on DMA issue. Do not rely on the golden check for ordering.

**Warning signs:**
Dispatch code loops over banks testing only `state == READY`. No test runs a fast-DRAM config with odd `k/8`.

**Phase to address:** P2 (code), P3 (`--k 24 --dram-latency 1 --dram-bw 512`).

---

### Pitfall 5: Accounting identity passes while attribution is wrong

**What goes wrong:**
`total == mac + drain + stall_dram + stall_sram` only shows that each counted tick landed in one bucket. Off-by-one DMA timing, drain counted as stall, or a phantom final tick all satisfy it. Other forms break it: adding `drain_cycles += 8` without advancing `total_cycles`, or `continue` paths that skip the increment.

**Why it happens:**
The identity is the only listed timing invariant, so it gets treated as proof. `DESIGN.md` step 4 says to "count drain/writeback ticks" inside the MAC branch, and to "mark done" inside the SRAM stall branch.

**How to avoid:**
- One `if / else if` chain per tick: MAC, drain, DRAM wait, SRAM stall. Exactly one increment, then one `total_cycles++`. One drain tick per loop iteration.
- Test `done` **before** counting a tick: all tiles dispatched, grid not busy or draining, DMA idle.
- Fix the DMA convention: issued on tick T, first decrement on T+1, `READY` and dispatchable on T+`dma_ticks`. Test `ticks_left <= 0`, not `== 0`.
- Assert exact hand-computed counts, not only the identity.

**Expected values under these semantics** (bank held through drain, fixed single-buffer):

| Config (`m k n`, flags) | Total | MAC | Drain | DRAM | SRAM |
|---|---|---|---|---|---|
| 8 8 8 | 44 | 8 | 8 | 28 | 0 |
| 8 16 8 | 72 | 16 | 8 | 48 | 0 |
| 8 16 8, no double buffer | 80 | 16 | 8 | 56 | 0 |
| 64 64 64 | 14352 | 4096 | 512 | 9744 | 0 |
| 64 64 64, no double buffer | 18944 | 4096 | 512 | 14336 | 0 |
| 64 64 64, `--dram-latency 1` | 5065 | 4096 | 512 | 457 | 0 |
| 64 64 64, latency 1, no double buffer | 9216 | 4096 | 512 | 4608 | 0 |

Default `bytes_from_dram` is 262144 (512 transfers x 512 B). Verify 8 8 8 by hand (28 + 8 + 8) before trusting the rest.

**Warning signs:**
Totals off by exactly 1, or by `total_tiles` or `8 * output_tiles`. `stall_sram_full == 1` on every run (terminal tick counted).

**Phase to address:** P1 (semantics), P3 (oracles).

---

### Pitfall 6: "Fixing" `stall_sram_full = 0` or a memory-bound result

**What goes wrong:**
Someone expects every bucket to be non-zero, or expects double buffering to remove DRAM stalls, and bends the model until it does.

**Why it happens:**
- `SRAM_FULL` is unreachable under this tick order: prefetch and dispatch run before classification, so an idle grid with an idle DMA and remaining work cannot occur. It was 0 in every one of 240 modeled configs.
- At defaults a DMA takes 28 ticks (20 latency + 8 transfer) and a MAC takes 8. One DMA slot means latency is never overlapped with another transfer. Double buffering hides at most 8 of 28 ticks: 1.32x speedup, about 68% DRAM stall.

**How to avoid:**
Document both as expected. Assert `stall_sram_full == 0` with a comment explaining why. Keep the counter for the output contract. For a compute-bound demo use `--dram-latency 1` (ON 5065 vs OFF 9216, 1.82x). `--dram-latency 0` is rejected by `validate_config`.

**Warning signs:**
New conditions added only to make SRAM stalls appear. A second in-flight DMA added without a design decision.

**Phase to address:** P3 (test), P5 (explain).

---

### Pitfall 7: Golden check that cannot fail, or fails correct results

**What goes wrong:**
- NaN or empty `C` returns `PASS` today (`src/check.cpp`).
- `acc += per_tile_partial` changes summation order. Measured max error: 0 at n=64, 0.002 at 128, 0.078 at 256, 0.69 at 512. Everything above n=64 fails `1e-3`, and the default size hides it.
- At n=512, `C` reaches about 612,000, where one float ulp is 0.0625. Absolute `1e-3` then means bit-exact.
- Loosening the tolerance until it passes can hide real bugs.

**Why it happens:**
The default size sums exactly, so both the order bug and the tolerance bug are invisible at 64.

**How to avoid:**
- Fail on any non-finite error; require `data.size() == rows * cols`. Do this **before** the tick loop.
- Accumulate one product at a time into `acc`, `p` ascending, `k_tile` ascending. This matched the reference exactly at all four sizes with FP contraction off, default, and fast.
- If adding a relative term, use `err <= abs_tol + rel_tol * |golden|`. `rel_tol=1e-5` passed partial-sum order up to 512; `1e-6` did not (15,467 elements failed). This was measured only for `fill_deterministic`.
- Add negative tests at n=64 and n=512: drop one `k_tile`, and inject one NaN; both must FAIL.

**Warning signs:**
`max_abs_err` is non-zero with ordered accumulation. No test has ever seen the loop's check report FAIL.

**Phase to address:** P1 (check), P2 (kernel order), P3 (large-n tests).

---

### Pitfall 8: Trace that disagrees with stats or misleads the viewer

**What goes wrong:**
- DMA span recorded with `dur = dma_ticks + 1` partially overlaps the next DMA. Perfetto moves such slices to an overflow track; its stats also list a drop path for overlaps.
- The last open STALL interval is never flushed, or a `B` has no `E`.
- One event per tick: 14,352 slivers at default size, unreadable.
- `DESIGN.md` lists only DMA, MAC, STALL lanes, so drain looks like idle time.

**Why it happens:**
Trace emission is added last, as logging, with its own timing arithmetic separate from the counters.

**How to avoid:**
- Coalesce into `X` events: DMA `ts=issue, dur=dma_ticks`; MAC `ts=dispatch, dur=8`; stalls as merged runs, flushed after the loop.
- Emit `DRAIN` on the MAC track (grid does MAC or drain, never both).
- Test by parsing `events()`: sum of `dur` per name equals the matching stat; no overlap within a track; MAC + DRAIN + stall intervals exactly tile `[0, total_cycles)`.

**Warning signs:**
`SliceTracker` overlap errors in Perfetto's info page. Extra DMA rows. Trace ends before `total_cycles`.

**Phase to address:** P4.

---

### Pitfall 9: Invariants that do not actually run or report

**What goes wrong:**
`assert_tick_invariants` compiles out under `NDEBUG`, so a Release demo checks nothing, although `PROJECT.md` requires invariants on every run. When it does fire, the error text is not printed. `check_finished_invariants` does not require idle DMA and grid, `EMPTY` banks, or `completed_dma_transfers == total_tiles`. A `LOADING` bank with an idle DMA goes undetected.

**Why it happens:**
The scaffold has no production caller yet, so these gaps have never surfaced.

**How to avoid:**
Call `check_tick_invariants` at the end of each tick and throw with `result.error`. Call `check_finished_invariants` after the loop. Add the missing end-state checks. Increment `completed_dma_transfers` and `bytes_from_dram` together. Return non-zero on golden FAIL.

**Warning signs:**
Bare `assert` abort with no rule name. `sim_npu` exits 0 after printing `FAIL`.

**Phase to address:** P2 (wiring), P3 (tests).

## Technical Debt Patterns

| Shortcut | Immediate Benefit | Long-term Cost | When Acceptable |
|----------|-------------------|----------------|-----------------|
| Tick loop inside `main.cpp` | Fast to write | Cannot unit-test stats or trace | Never; use `src/sim.cpp` in `sim_lib` |
| Compute the whole 8x8x8 product on the last MAC tick | Simple kernel | No per-tick data movement | Acceptable in v1 if order stays ascending `p` |
| Idealized `kMacCycles = 8`, no skew or fill | Simple accounting | Cycle counts do not predict real hardware | Acceptable if documented (real arrays add skew; LOW confidence on exact formula) |
| Single DMA slot, unpipelined latency | Matches `DMA` struct | Latency dominates results | Acceptable in v1; say so in the walkthrough |
| Update code but not `DESIGN.md` | Saves minutes | Next phase reintroduces the literal-spec bugs | Never |
| Per-tick trace events | Trivial to emit | Unreadable, large files | Temporary debugging only |

## Integration Gotchas

| Integration | Common Mistake | Correct Approach |
|-------------|----------------|------------------|
| Perfetto time units | Expecting `displayTimeUnit: "ns"` to rescale | `ts`/`dur` are microseconds and the key is ignored; keep integers and state "1 µs = 1 cycle" |
| Perfetto slice rules | Partially overlapping `X` events on one track | Slices must nest or be disjoint; intervals are half-open |
| `TraceWriter` output | Trusting `write_file` success | It checks only the open; flush and check the stream, then print "Trace written" |
| Report vs trace order | `print_report` claims the trace was written before writing it | Run, write trace, then print |
| CMake / CTest | New `sim.cpp` or test file not listed | Add to `sim_lib` and `sim_tests` in `CMakeLists.txt` |

## Performance Traps

| Trap | Symptoms | Prevention | When It Breaks |
|------|----------|------------|----------------|
| Per-tick events with string members | High memory, slow `to_json` | Coalesce intervals | Around 512x512x512 (millions of ticks) |
| Copying `SimState` or `Matrix` inside the loop | Run time grows with matrix size per tick | Pass by reference | n of 256 and up |
| `int` tile counts and DMA ticks | Negative counts, hang | Cap dimensions, latency, and bandwidth in `validate_config` | About 10328 cubed, or values near `INT_MAX` |

## Security Mistakes

Local CLI with no network or secrets; risk is low. The relevant items are input validation: out-of-range integers truncate silently, `--abs-tol inf` makes the golden check pass any finite error, and `--trace` overwrites any writable file. Handle the first two in P1.

## UX Pitfalls

| Pitfall | User Impact | Better Approach |
|---------|-------------|-----------------|
| Demo shows only the default config | Double buffering looks weak with no explanation | Show ON/OFF at default and at `--dram-latency 1` |
| Stall percentage presented as hardware fact | Wrong conclusions | State the model limits: one DMA slot, idealized MAC and drain, no C writeback traffic, no tile reuse |
| Empty SRAM_FULL lane unexplained | Looks like a bug | Explain it is unreachable by construction |

## "Looks Done But Isn't" Checklist

- [ ] **Golden check:** passes at 64 only — run n=128 and a NaN/dropped-tile negative test
- [ ] **Double buffer:** ON and OFF totals differ; OFF has zero DMA/MAC/drain overlap
- [ ] **`k > 8`:** terminates and matches the oracle table
- [ ] **Fast DRAM, odd `k/8`:** `--k 24 --dram-latency 1 --dram-bw 512` dispatches in schedule order
- [ ] **Non-square shapes:** `--m 8 --k 24 --n 40` catches m/n index swaps
- [ ] **Accounting:** exact counts asserted, not just the identity
- [ ] **Trace:** per-name durations equal stats; last interval present
- [ ] **Release build:** invariants still execute
- [ ] **Determinism:** two runs give identical `Stats` and trace bytes

## Recovery Strategies

| Pitfall | Recovery Cost | Recovery Steps |
|---------|---------------|----------------|
| Data path bypasses banks | MEDIUM | Redirect MAC reads to banks, add poisoning, rerun golden |
| Single-buffer overlap | LOW | Tighten prefetch guard, add overlap check |
| Lifecycle / drain mismatch | MEDIUM | Adopt the state table, rework step 4, recompute oracles |
| Wrong accounting semantics | MEDIUM | Restate convention, one classification chain, update expected values |
| Summation order | LOW | Accumulate directly into `acc` |
| Trace disagrees with stats | LOW | Emit from the same branch that increments the counter |

## Pitfall-to-Phase Mapping

| Pitfall | Prevention Phase | Verification |
|---------|------------------|--------------|
| 1. Data path disconnected | P1, P2 | Skipping the DMA copy makes golden FAIL |
| 2. Single-buffer no-op | P1, P2, P3 | 18944 vs 14352; zero overlap ticks when OFF |
| 3. Bank/drain lifecycle | P1, P2 | 8 16 8 gives 72; watchdog never fires |
| 4. Out-of-order dispatch | P2, P3 | Order assert holds with fast DRAM and odd `k/8` |
| 5. Attribution errors | P1, P3 | Oracle table matches |
| 6. Forcing stall results | P3, P5 | `stall_sram_full == 0` asserted and explained |
| 7. Golden check | P1, P2, P3 | Negative tests FAIL; n=512 PASS |
| 8. Trace mismatch | P4 | Trace-to-stats reconciliation test; clean Perfetto import |
| 9. Invariants not running | P2, P3 | Injected violation throws with rule name in Release |

**Ordering note:** P1 must come first. Pitfall 1's poison test depends on the NaN fix, and Pitfalls 2, 3, and 5 are spec defects or gaps that are cheaper to settle in `DESIGN.md` than in code. P1 to P3 need no external research. P4 should include one manual load into ui.perfetto.dev.

## Sources

- Repo (HIGH): `DESIGN.md`, `.planning/codebase/CONCERNS.md`, `.planning/PROJECT.md`, `include/sim/*.hpp`, `src/*.cpp`, `CMakeLists.txt`
- Local measurements (HIGH for FP results; MEDIUM for cycle values until the C++ loop reproduces them)
- Perfetto Chrome JSON support (MEDIUM): https://github.com/google/perfetto/blob/main/docs/getting-started/other-formats.md
- Perfetto overlap handling (MEDIUM): https://github.com/google/perfetto/blob/main/src/trace_processor/importers/common/slice_tracker.cc and https://github.com/google/perfetto/blob/main/src/trace_processor/storage/stats.h
- SCALE-Sim README, for how an established systolic simulator separates compute cycles from memory stalls (context only): https://github.com/scalesim-project/SCALE-Sim

**Not verified:** no trace was loaded into Perfetto, and no survey of post-mortems from other NPU simulators was possible.

---
*Pitfalls research for: cycle-approximate NPU systolic matmul simulator*
*Researched: 2026-12-23*
