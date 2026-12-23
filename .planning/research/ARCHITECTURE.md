# Architecture Research

**Domain:** Cycle-approximate systolic-array / NPU matmul simulator (C++17, single-threaded)
**Researched:** 2026-12-23
**Confidence:** HIGH for integration with the existing code (source read + prototype run). MEDIUM for ecosystem patterns (three reference simulators' source/README read; web search was not available).

## Standard Architecture

### How these simulators are usually structured

| Style | Example | How time advances | What it gives | Relevance to `sim_npu` |
|-------|---------|-------------------|---------------|------------------------|
| Demand-trace replay | SCALE-Sim | Compute model emits per-cycle SRAM demand matrices; a memory model replays them and adds stall cycles | Fast cycle/bandwidth estimates | Borrow the compute-model / memory-model split and `total = compute + stall` |
| Component-ticked cycle level | STONNE | `while (!finished)`: each unit's `cycle()` in a fixed order, `n_cycles++`; memory controller is an FSM that owns termination | Cycle counts with data really moving | **Closest match.** Fixed order, data moves through the model |
| RTL + functional split | Gemmini (Verilator vs. Spike) | RTL clock; Spike is functional only and gives no performance metrics | Ground truth timing | Borrow decoupled load / execute. RTL is out of scope |

Components common to all three: workload tiler/scheduler, DMA or memory controller, DRAM model, on-chip SRAM staging buffers, PE array (with accumulators), clock driver, statistics, trace output, and an independent functional reference.

`sim_npu` already has every one of these except the **clock driver and scheduler**. v1 is one new module, not a restructuring.

### System Overview

```text
┌───────────────────────────────────────────────────────────────────┐
│ Shell: src/main.cpp   parse → build → run → finish → exit code    │
├───────────────────────────────────────────────────────────────────┤
│ Engine (NEW): src/simulator.cpp                                   │
│   complete_dma → prefetch → dispatch → step_grid → record/advance │
│        │            │           │           │            │        │
├────────┼────────────┼───────────┼───────────┼────────────┼────────┤
│ Machine state: SimState                                  │        │
│   ┌──────┐  ┌─────────┐  ┌───────────┐  ┌───────┐  ┌─────┴──────┐ │
│   │ Dram │→ │ DmaSlot │→ │ banks[2]  │→ │ Grid  │  │ Stats,     │ │
│   │ A,B,C│  │ 1 xfer  │  │ A/B tiles │  │ + acc │  │ TraceWriter│ │
│   └──▲───┘  └─────────┘  └───────────┘  └───┬───┘  └────────────┘ │
│      └───────────── write_c_tile ───────────┘   (writer is        │
│                                                  outside SimState)│
├───────────────────────────────────────────────────────────────────┤
│ Referees: invariants (every tick + end) · check (golden) · report │
└───────────────────────────────────────────────────────────────────┘
```

### Component Responsibilities

| Component | Owns | Reads | Writes | Status |
|-----------|------|-------|--------|--------|
| `simulator` | Tick order, state transitions, cycle attribution | All of `SimState` | All of `SimState`, `TraceWriter` | **New** |
| DMA step (in `simulator`) | One in-flight transfer, its countdown | `dram.a`, `dram.b`, schedule | `dma`, bank EMPTY→LOADING→READY, `bytes_from_dram`, `completed_dma_transfers` | New |
| Banks (`BufferBank`) | Staged A/B tile + lifecycle | — | Passive data | Exists |
| Grid step (in `simulator`) | MAC countdown, MAC math, drain | Computing bank | `grid`, `acc`, `dram.c`, bank →EMPTY | New |
| `tiles` | Tile order, extract A/B, write C | `Matrix` | Tile vectors, `Matrix` | Exists |
| `Stats` | Six counters | — | Only `simulator` increments them | Exists |
| `invariants` | Consistency rules | `SimState` | Nothing | Exists |
| `check` | Golden comparison | `dram.a/b/c` | `CheckResult` | Exists, needs NaN/size/tolerance fix |
| `TraceWriter` | Event list, JSON | — | File | Exists |
| `report` | Stdout contract | config, stats, check | `std::ostream&` | Exists |

**Boundary rules**
- Only `simulator` mutates machine state after `make_state`.
- `check`, `invariants`, `report`, `trace` never mutate state. `trace` knows nothing about `SimState`.
- `check` must not share arithmetic code with the grid step; `reference_matmul` stays an independent oracle.

## Recommended Project Structure

```text
include/sim/simulator.hpp   # NEW: SimResult run_simulation(SimState&, TraceWriter&);
src/simulator.cpp           # NEW: step functions + span coalescer in anonymous namespace
tests/test_simulator.cpp    # NEW: cycle counts, golden, overlap, determinism
src/main.cpp                # EDIT: run, finish, exit code
src/check.cpp               # EDIT: non-finite / size / tolerance fixes
CMakeLists.txt, tests/test_harness.hpp, tests/test_main.cpp   # EDIT: register files
```

### Structure Rationale

- **One `simulator.cpp`, not `dma.cpp` / `grid.cpp` / `scheduler.cpp`:** the behaviour is in the *order* of the steps. Keep them visible in one file as small functions. Split only if v2 adds a second DMA or grid model.
- **`simulator`, not `sim`:** `.planning/codebase/STRUCTURE.md` and `CONCERNS.md` propose different names; `sim` is already the namespace.

## Architectural Patterns

### Pattern 1: Fixed-order single tick with one attribution branch

**What:** Every tick runs the same five steps. Step 4 returns *what this tick was* (`Mac`, `Drain`, `DramWait`, `SramFull`). Stats and trace both come from that one value.
**When to use:** Always here. It makes the accounting identity true by construction.
**Trade-off:** A completion in step 1 is usable by steps 2 and 3 in the same tick (zero handoff latency). This is a deliberate idealization.

```cpp
while (!state.done) {
  complete_dma(state);                        // 1
  prefetch(state);                            // 2
  dispatch(state);                            // 3
  const Activity what = step_grid(state);     // 4: increments exactly one bucket
  record(lanes, state, what, trace);          // 5: before cycle++
  ++state.cycle;
  ++state.stats.total_cycles;
  state.done = all_work_finished(state);      // after counting: no phantom tick

  const InvariantResult inv = check_tick_invariants(state);
  if (!inv.ok) throw std::logic_error(inv.error);
}
```

`all_work_finished` = `next_compute == total_tiles && !grid.busy && !grid.draining && !dma.busy`.

Call `check_tick_invariants` and throw, not `assert_tick_invariants`: the latter compiles out under `NDEBUG` and does not print the reason, while the requirement is "on every run".

### Pattern 2: Explicit predicates for the state machines

| Step | Exact rule |
|------|-----------|
| 1 Complete DMA | `busy && --ticks_left == 0` → extract A and B tiles **now**, bank `READY`, add bytes, `++completed_dma_transfers`, reset slot |
| 2 Prefetch | `!dma.busy && next_prefetch < total && (double_buffer \|\| all banks EMPTY)` → first `EMPTY` bank becomes `LOADING` |
| 3 Dispatch | `!busy && !draining` and a `READY` bank has `tile_index == next_compute` → `COMPUTING`, `++next_compute` |
| 4a MAC | `busy`: `--cycles_remaining`; at 0 accumulate. Last `k_tile`: `busy=false, draining=true` (bank stays `COMPUTING`). Else: release bank |
| 4b Drain | `else if draining`: `--drain_remaining`; at 0 `write_c_tile`, zero `acc`, release bank |
| 4c Stall | `else`: DMA busy with `LOADING` bank → `stall_dram_wait`; otherwise `stall_sram_full` |

These differ from the `DESIGN.md` text in four places, and `DESIGN.md` should be updated to match:
1. **Single-buffer predicate.** `DESIGN.md` says "only start when `grid.busy == false`". On the DMA-completion tick the grid is not yet busy, so the other bank starts loading. In the prototype this made `--no-double-buffer` produce *exactly* the double-buffer numbers.
2. **Drain** is its own tick-consuming branch and blocks dispatch.
3. **Bank release** happens after every `k_tile`, not only the last (otherwise `k > 8` deadlocks).
4. **`done`** is decided after the tick is counted.

### Pattern 3: Functional data follows the timing path

**What:** Tile data is copied into a bank when its DMA completes; the MAC reads only from the computing bank; `C` is written only from `acc` at drain end.
**Why:** The golden check then tests the scheduler too. A premature dispatch or clobbered bank produces a wrong `C`.
**Kernel:** add each product straight into `acc` with `p` ascending, `k_tile` ascending:

```cpp
for (int r = 0; r < kTileDim; ++r)
  for (int c = 0; c < kTileDim; ++c)
    for (int p = 0; p < kTileDim; ++p)
      acc[r * kTileDim + c] += a[r * kTileDim + p] * b[p * kTileDim + c];
```

This keeps the same summation order as `reference_matmul`. The prototype measured `max_abs_err = 0` at 256³ (Apple clang 16, arm64, `-O2`). Do not build an 8×8 partial and then add it to `acc`; that reorders the float sum. The tolerance fix in `check` is still wanted for robustness.

### Pattern 4: Coalesced trace spans

**What:** Each lane holds `(current_label, start_cycle)`. Each tick, pass the label for this tick (empty = idle). On change, emit one `add_complete` for the old span. Flush after the loop.

| Lane | Label | Source |
|------|-------|--------|
| DMA | `DMA m0 n0 k1 -> bank1` | `dma.busy` after step 2 |
| MAC | `MAC m0 n0 k1`, `DRAIN m0 n0` | step 4 activity |
| STALL | `DRAM_WAIT`, `SRAM_FULL` | step 4 activity |

Tile coordinates in labels keep back-to-back transfers from merging. Putting `DRAIN` on the MAC lane is a recommendation: it is grid occupancy, not a stall, and `TraceTrack` has no fourth lane.

**Testable:** summed `dur` per label class equals the matching `Stats` counter.

## Data Flow

### Control/timing flow

```text
schedule.next_prefetch ──► prefetch ──► DmaSlot ──(dma_ticks)──► bank READY
schedule.next_compute  ──► dispatch ◄───────────────────────────┘
                              ▼
                        grid busy (8) ──► [last k] draining (8) ──► bank EMPTY ──► prefetch
                              ▼
                     one Activity per tick ──► Stats + trace lanes
```

### Data flow

```text
fill_deterministic → A, B → make_state → dram.a / dram.b
  → (DMA complete) extract_a_tile / extract_b_tile → bank.a_tile / b_tile
  → (MAC end) acc += A_tile × B_tile      [all k_tile passes]
  → (drain end) write_c_tile → dram.c
  → check_against_reference(dram.c, dram.a, dram.b)
```

`bytes_from_dram` counts A+B tile loads only (512 B each). C writeback is drain ticks, no bytes.

### End-of-run flow

```text
run_simulation (loop + golden check) → SimResult
  → check_finished_invariants(state, result.check)
  → trace.write_file → print_report → exit 0, or 1 if check/invariant failed
```

Write the trace and print the report **even on FAIL**; they are the debugging evidence. `print_report` already prints the config summary, so remove the separate call in `main.cpp`.

### Expected numbers (prototype against the existing `sim_lib`)

Defaults are latency 20, bw 64 (`dma_ticks` = 28). All runs passed tick and finished invariants.

| Config | Total | MAC | Drain | Stall DRAM | Stall SRAM |
|--------|-------|-----|-------|-----------|-----------|
| 8×8×8, double | 44 | 8 | 8 | 28 | 0 |
| 16×8×24, double | 184 | 48 | 48 | 88 | 0 |
| 64³, double | 14352 | 4096 | 512 | 9744 | 0 |
| 64³, single | 18944 | 4096 | 512 | 14336 | 0 |
| 64³, double, lat 4 bw 128 (`dma_ticks` = 8) | 4616 | 4096 | 512 | 8 | 0 |
| 64³, single, lat 4 bw 128 | 8704 | 4096 | 512 | 4096 | 0 |

Use these as test oracles. Two consequences:
- **`stall_sram_full` is 0 in every run.** With prefetch ahead of classification, an idle grid always has a DMA in flight while work remains. Keep the counter and document it; do not invent stalls to fill it.
- **Default settings are DRAM-bound** (28-tick load vs. 8-tick MAC). The demo should include the lat 4 / bw 128 pair, where double buffering removes nearly all stall.

## Suggested Build Order

```text
[1] check fixes ─────────────────────────────┐  (independent)
[2] engine core ─► [3] trace lanes ─► [4] CLI finish ─► [5] demo docs
```

| Step | Build | Depends on | Done when |
|------|-------|-----------|-----------|
| 1 | `check`: non-finite, `data.size()`, relative+absolute tolerance | nothing | NaN / empty / large-`n` tests |
| 2 | `simulator`: all five steps incl. drain, both buffer modes, stats, per-tick invariants | existing `state`, `tiles`, `invariants`, `check` | table above reproduced; no tick has both MAC and DMA in single mode |
| 3 | Span coalescer + lanes | 2 (needs `Activity`) | span sums equal stats; two runs give identical JSON |
| 4 | `main.cpp`: finished invariants, write trace, report, exit codes | 1–3 | stdout matches `DESIGN.md` |
| 5 | Walkthrough; update `DESIGN.md` for the four differences | 4 | commands reproduce the numbers |

Ordering notes:
- Do not split step 2 into "timing first, math later": the golden check is the best test of the scheduler.
- Do not defer single-buffer mode: it is one predicate, and it is the comparison the trace exists to show.
- Within step 2, bring up 8×8×8, then `k = 16` (multi-pass `acc`), then 64³.

## Scaling Considerations

The scale axis is problem size, not users.

| Concern | 64³ (default) | 256³ | 512³ |
|---------|---------------|------|------|
| Ticks | 14k | 918k | ~7.3M |
| Tick loop | trivial | fine | fine; per-tick invariant check is cheap |
| Trace (estimated) | a few thousand events | ~100k events | ~1M events; may be heavy for Perfetto |
| Golden check | trivial | fine | O(n³) becomes noticeable |

**First bottleneck:** trace size. Coalescing is enough for v1; add a no-trace option only if needed.

## Modeling Limits to State in the Docs

- MAC is a flat 8 ticks. A real 8×8 output-stationary array also has input skew (SCALE-Sim adds it to its demand matrices), so real per-tile latency is higher. Report "cycle-approximate", not hardware-accurate.
- One DMA in flight; latency is not pipelined across transfers.
- Every tile reloads both A and B; no reuse of B tiles across `m`.
- Trace `ts` is in µs by format convention: read 1 µs as 1 cycle.

## Anti-Patterns

### Anti-Pattern 1: Re-deriving the tick's activity from post-step state
**What people do:** After step 4, inspect `grid.busy` to decide the trace label or bucket.
**Why it's wrong:** The last MAC or drain tick has already cleared the flag, so it is mislabeled.
**Do this instead:** Step 4 returns the activity.

### Anti-Pattern 2: Falling through from MAC into drain in one tick
**Why it's wrong:** Two buckets charged, or a drain tick lost; `total == mac + drain + stalls` breaks.
**Do this instead:** `if / else if / else`, exactly one per tick.

### Anti-Pattern 3: Copying tile data at DMA issue
**Why it's wrong:** A premature dispatch still computes correctly, hiding scheduler bugs.
**Do this instead:** Copy at completion.

### Anti-Pattern 4: One trace event per cycle
**Why it's wrong:** `TraceEvent` holds three strings and `to_json` builds the whole document in memory.
**Do this instead:** Coalesced spans.

### Anti-Pattern 5: Component class hierarchy with virtual `cycle()`
**Why it's wrong:** STONNE needs it for swappable network fabrics. Here there is one of each unit, and it would fight the existing structs-plus-free-functions design.
**Do this instead:** Free functions over `SimState`.

## Integration Points

### External Services

| Service | Integration Pattern | Notes |
|---------|---------------------|-------|
| Perfetto UI | Load `out.json` manually | Integer `ts`/`dur`; no code dependency |

### Internal Boundaries

| Boundary | Communication | Notes |
|----------|---------------|-------|
| `main` ↔ `simulator` | `run_simulation(SimState&, TraceWriter&) → SimResult` | `SimResult` already declared in `types.hpp` |
| `simulator` ↔ `tiles` | `extract_*`, `write_c_tile`, `tile_from_index`, `tile_index` | No bounds checks; pass schedule-derived coords only |
| `simulator` ↔ `invariants` | `check_tick_invariants` each tick | Requires `completed_dma_transfers` updated with bytes; draining bank must be `COMPUTING` |
| `simulator` ↔ `trace` | `add_complete` only | `begin_span`/`end_span` not needed |
| `simulator` ↔ `check` | `check_against_reference` after loop | Throws on shape mismatch |

## Sources

- Project: `DESIGN.md`, `.planning/PROJECT.md`, `.planning/codebase/{ARCHITECTURE,STRUCTURE,CONCERNS}.md`, `include/sim/*.hpp`, `src/*.cpp` (HIGH)
- Prototype of the recommended loop compiled against the existing sources (throwaway, `/tmp/simres/proto.cpp`, not part of the repo) (HIGH for the numbers above)
- [SCALE-Sim](https://github.com/scalesim-project/SCALE-Sim): `single_layer_sim.py`, `memory/double_buffered_scratchpad_mem.py`, `compute/systolic_compute_os.py` (MEDIUM)
- [STONNE](https://github.com/stonne-simulator/stonne): `STONNEModel.cpp` (`Stonne::cycle`), `OSMeshSDMemory.cpp` (MEDIUM)
- [Gemmini](https://github.com/ucb-bar/gemmini): README, "Decoupled Access/Execute", "Systolic Array", "DMA" (MEDIUM)

---
*Architecture research for: cycle-approximate systolic NPU matmul simulator*
*Researched: 2026-12-23*
