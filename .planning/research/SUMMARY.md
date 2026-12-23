# Project Research Summary

**Project:** sim_npu
**Domain:** Deterministic, cycle-approximate C++17 simulator of an 8x8 output-stationary systolic array (`C = A x B`) with Chrome/Perfetto traces
**Researched:** 2026-12-23
**Confidence:** HIGH for stack, architecture and repo-specific pitfalls; MEDIUM for comparisons with other simulators

## Executive Summary

`sim_npu` is a small component-ticked simulator: one loop advances DMA, two SRAM banks and one grid in a fixed order, and each tick is charged to exactly one cycle bucket. The scaffold already has almost every part (state, tiles, invariants, golden check, trace writer, report). What is missing is the tick engine. Build it as one new module, `src/simulator.cpp`, with free functions over `SimState`. Add no libraries. Tile data must follow the timing path (DRAM to bank at DMA completion, bank to `acc`, `acc` to `C` after drain), so the golden check also tests the scheduler.

The main risk is in `DESIGN.md` itself. Followed literally, its tick order makes `--no-double-buffer` give the same numbers as double buffering, deadlocks when `k > 8` (the bank is released only on the last `k_tile`), has no drain step although the types do, and can count a phantom final tick. Settle these in the spec before writing the loop. The accounting identity will not catch wrong attribution, so assert exact cycle counts.

Two results look like bugs but are expected. `Stall SRAM` is always 0 under this tick order. The default run is DRAM-bound (28-tick DMA against 8-tick MAC), so double buffering gives about 1.32x, not 2x. Do not change the model to hide either; show a balanced configuration next to the default in the demo.

## Key Findings

### Recommended Stack

Keep what is there. The tick loop, stats, writeback, golden check, trace and demo need only the standard library, CMake/CTest and `sim_lib`. The stack work is three small build and test changes. Details: [STACK.md](STACK.md).

**Core technologies:**
- C++17, extensions off: simulator and checks. Already in place.
- CMake + CTest: raise the minimum from 3.16 to 3.20 so `ctest --test-dir` is supported.
- AppleClang 16 (arm64): no toolchain change; ASan and UBSan work locally.
- Existing `TraceWriter` (Chrome Trace JSON): its output imported cleanly into Perfetto v60.0 `trace_processor`.

**Build and test changes:**
- Add `-ffp-contract=off` to all targets for the same float results across compilers.
- Enforce invariants with `check_tick_invariants` plus `throw`, since `assert()` disappears under `NDEBUG`.
- Add a CTest determinism test (run twice, compare bytes) and an opt-in ASan/UBSan build.

### Expected Features

Details: [FEATURES.md](FEATURES.md). IDs below (T, D) are from that file.

**Must have (table stakes):**
- Tick loop with DMA model, two-bank lifecycle, single-buffer mode, compute on bank data, and drain (T1-T6)
- Golden check that fails on NaN, Inf or size mismatch, stays valid at `n >= 128`, and sets a non-zero exit code (T7-T9)
- Exclusive cycle buckets, bytes moved, the `DESIGN.md` stdout report, invariants each tick and at end (T10-T13)
- Byte-identical repeat runs, trace with DMA/MAC/STALL lanes, bounded CLI inputs (T14-T16)

**Should have (in v1):**
- Readable Perfetto timeline with tile coordinates in slice names (D1, D4)
- Hand-derived cycle counts as tests, and trace totals that reconcile with `Stats` (D2, D3)
- Demo walkthrough comparing DRAM-bound and balanced runs (D5)

**Defer:**
- v1.x: overlap ("hidden DMA") counter, parameter sweep to CSV, counter tracks (D6-D8)
- v2+: skewed operand timing, weight-stationary mode or parametric array size (D9, D10)

**Do not build:** per-PE/RTL modelling, detailed DRAM, multiple outstanding DMAs, C writeback DMA, partial tiles, tile reuse, multithreading, energy or area estimates.

### Architecture Approach

Each tick runs complete DMA, prefetch, dispatch, step grid, record and advance. Step 4 returns what the tick was (`Mac`, `Drain`, `DramWait`, `SramFull`), and both stats and trace use that one value. Do not re-derive it from state afterwards, and do not add a class hierarchy with virtual `cycle()`. Details: [ARCHITECTURE.md](ARCHITECTURE.md).

**Major components:**
1. `simulator` (new): tick order, state transitions, cycle attribution, trace span coalescing. The only mutator of machine state after `make_state`.
2. Existing state and helpers (`SimState`, banks, DMA slot, grid, `tiles`): data and tile order.
3. Referees (`invariants`, `check`, `report`): read only. `check` shares no arithmetic with the grid step.
4. `main`: run, final invariants, write trace, print report, exit code.

**Semantics to lock in `DESIGN.md`:**

| Topic | Rule |
|-------|------|
| DMA timing | Issued on tick T, first decrement on T+1, dispatchable on T+`dma_ticks`; test `ticks_left <= 0` |
| Prefetch, single-buffer | Only when all banks are `EMPTY` and the grid is neither busy nor draining |
| Dispatch | `!busy && !draining`, and the `READY` bank's tile equals schedule item `next_compute` |
| MAC ends, not last `k_tile` | Release the bank, keep `acc` |
| MAC ends, last `k_tile` | Start drain; bank stays `COMPUTING` |
| Last drain tick | Write `C`, zero `acc`, release the bank |
| Attribution | MAC, else drain, else DRAM wait, else SRAM full. One bucket per tick, one drain tick per iteration |
| Termination | Decide `done` after counting the tick's work, so no empty final tick is counted |

The research files word the termination rule differently ("test before counting" and "decide after counting"). Both mean the same thing: the loop stops right after the last working tick.

### Critical Pitfalls

Details: [PITFALLS.md](PITFALLS.md).

1. **`--no-double-buffer` is a silent no-op.** Use the all-banks-`EMPTY` prefetch guard and add an invariant that DMA never overlaps MAC or drain when buffering is off.
2. **Inconsistent bank and drain lifecycle** (deadlock at `k > 8`, invariant abort, clobbered `acc`). Write the state table above into the spec and add a max-tick watchdog.
3. **Golden check that cannot fail, or fails correct results.** Today NaN or empty `C` passes. Accumulating per-tile partials changes summation order and exceeds `1e-3` from `n = 128`. Add one product at a time into `acc`, with `p` and `k_tile` ascending.
4. **Compute disconnected from timing, or out-of-order dispatch.** MAC reads only bank copies made at DMA completion; dispatch by schedule index. The golden check alone may miss ordering bugs, so test `--k 24 --dram-latency 1 --dram-bw 512`.
5. **Identity holds while attribution is wrong.** Assert exact counts (below), not only `total == mac + drain + stalls`.

### Expected Cycle Counts (test oracles)

Sizes are `m x k x n`; default latency 20 and bandwidth 64 unless noted.

| Config | Total | MAC | Drain | Stall DRAM | Stall SRAM |
|--------|-------|-----|-------|------------|------------|
| 8x8x8 | 44 | 8 | 8 | 28 | 0 |
| 8x16x8, double | 72 | 16 | 8 | 48 | 0 |
| 8x16x8, single | 80 | 16 | 8 | 56 | 0 |
| 64x64x64, double | 14352 | 4096 | 512 | 9744 | 0 |
| 64x64x64, single | 18944 | 4096 | 512 | 14336 | 0 |
| 64x64x64, latency 4, bw 128, double | 4616 | 4096 | 512 | 8 | 0 |
| 64x64x64, latency 4, bw 128, single | 8704 | 4096 | 512 | 4096 | 0 |

`bytes_from_dram` for 64x64x64 is 262144 in every configuration. These values come from throwaway models and a C++ prototype that assume the semantics above. If a rule changes, re-derive them. Check 8x8x8 by hand (28 + 8 + 8) first.

**Demo configuration:** the research files suggest three different fast-DRAM settings. Use `--dram-latency 4 --dram-bw 128`: DMA equals MAC at 8 ticks, giving the clearest contrast (about 1.89x, almost no stall). `--dram-latency 1` gives 1.82x; adding `--dram-bw 512` gives only 1.22x.

## Implications for Roadmap

Based on research, four phases (fits the project's `coarse` granularity):

### Phase 1: Spec Lock and Correctness Guardrails
**Rationale:** Spec defects are cheaper to fix in `DESIGN.md` than in code, and the NaN fix is needed before bank poisoning can prove the data path.
**Delivers:** Updated `DESIGN.md` tick semantics; golden check that fails on non-finite or wrong-size `C`; input bounds (including a finite `--abs-tol`); `-ffp-contract=off`, sanitizer option, CMake 3.20.
**Addresses:** T7, T8, T16
**Avoids:** Golden check that cannot fail; spec-driven single-buffer, lifecycle and accounting bugs

**Tolerance decision:** ordered accumulation is the primary fix. `PROJECT.md` also requires robustness to other summation orders, so add `err <= abs_tol + rel_tol * |golden|` with `rel_tol = 1e-5`. Because that bound is loose for large values (about 6 near 612,000), also test that the engine's `max_abs_err` is exactly 0 and that a dropped `k_tile` or injected NaN fails.

### Phase 2: Tick Engine and Cycle Oracles
**Rationale:** This is the core value, and everything downstream reads its stats. Keep timing, math and both buffer modes together, because the golden check is the best test of the scheduler.
**Delivers:** `run_simulation` in `src/simulator.cpp`; stats; `C` writeback; per-tick and end-state invariants (idle DMA and grid, empty banks, transfers equal tile count); watchdog; oracle tests.
**Uses:** Existing `state`, `tiles`, `invariants`, `check`
**Implements:** `simulator` engine (T1-T6, T10, T11, T13, D2)
**Avoids:** Pitfalls 1-6 and 9 in PITFALLS.md

Bring up in order: 8x8x8, then `k = 16`, then 64x64x64, then non-square and odd-`k/8` fast-DRAM cases.

### Phase 3: Trace, Report and CLI Finish
**Rationale:** Trace labels depend on the per-tick activity from Phase 2.
**Delivers:** Coalesced `X` spans for DMA, MAC (with `DRAIN` on the MAC lane) and STALL; `main` that runs, writes the trace, then prints; non-zero exit on failure, with trace and report still produced; `write_file` stream check; reconciliation and determinism tests.
**Addresses:** T9, T12, T14, T15, D1, D3, D4
**Avoids:** Trace that disagrees with stats; overlapping or unflushed slices; one event per tick

### Phase 4: Demo Walkthrough
**Rationale:** Commands and numbers are only trustworthy after tests pass (also a `PROJECT.md` requirement).
**Delivers:** Build, run and Perfetto walkthrough comparing ON/OFF at default and balanced settings.
**Addresses:** D5
**Avoids:** Unexplained empty SRAM-full lane; presenting stall percentages as hardware facts

State the model limits: flat 8-tick MAC with no skew, one unpipelined DMA, no tile reuse, no C writeback traffic, and 1 µs in Perfetto means 1 cycle.

### Phase Ordering Rationale

- Semantics before code, so oracles and implementation share one definition.
- The engine is one phase: splitting timing from math, or deferring single-buffer mode, removes the tests that expose scheduler bugs.
- Trace after engine, emitted from the same classification that increments counters.

### Research Flags

Phases likely needing deeper research during planning:
- None.

Phases with standard patterns (skip research-phase):
- **Phase 1:** defects are identified and fixes specified.
- **Phase 2:** loop rules, state table and oracles are given; a prototype already ran.
- **Phase 3:** Perfetto import rules were checked with `trace_processor`; add one manual load into ui.perfetto.dev.
- **Phase 4:** documentation only.

## Confidence Assessment

| Area | Confidence | Notes |
|------|------------|-------|
| Stack | HIGH | Local experiments and upstream sources; claims about the wider field are MEDIUM (no web search) |
| Features | MEDIUM | Repo facts and trace format HIGH; ecosystem comparison from READMEs and source |
| Architecture | HIGH | Source read plus C++ prototype; ecosystem patterns MEDIUM |
| Pitfalls | HIGH | Repo and float measurements HIGH; Perfetto behaviour MEDIUM; other simulators LOW |

**Overall confidence:** HIGH for planning this milestone

### Gaps to Address

- **`DESIGN.md` changes:** the semantics table and the relative tolerance term change the written spec. Confirm them in Phase 1.
- **Cycle oracles:** agreement between the research runs confirms the arithmetic, not the modelling choices. Reproduce them in the real C++ loop.
- **`rel_tol`:** measured only with `fill_deterministic`. Decide in Phase 1 whether it is a constant or a CLI flag.
- **Input bounds:** exact caps for dimensions, latency and bandwidth are not chosen. Set them in Phase 1 to prevent `int` overflow.
- **Large traces:** about 1M events estimated at 512x512x512. Coalescing is enough for v1.
- **GCC/Linux:** not tested.

## Sources

### Primary (HIGH confidence)
- `DESIGN.md`, `.planning/PROJECT.md`, `.planning/codebase/`, `include/sim/`, `src/` — spec, scaffold and known defects
- Local experiments — C++ loop prototype, float summation measurements, FMA assembly check, Perfetto v60.0 `trace_processor` import
- [Perfetto: other trace formats](https://perfetto.dev/docs/getting-started/other-formats) and [JSON tokenizer source](https://github.com/google/perfetto/blob/main/src/trace_processor/importers/json/json_trace_tokenizer.cc) — `ts` units, nesting rules
- [Trace Event Format](https://docs.google.com/document/d/1CvAClvFfyA5R-PhYUmn5OOQtYMH4h6I0nSsKchNAySU/preview) — event schema
- [Clang `-ffp-contract`](https://clang.llvm.org/docs/UsersManual.html), [GCC optimize options](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html) — float contraction defaults

### Secondary (MEDIUM confidence)
- [SCALE-Sim](https://github.com/scalesim-project/SCALE-Sim), [STONNE](https://github.com/stonne-simulator/stonne), [Gemmini](https://github.com/ucb-bar/gemmini), [ONNXim](https://github.com/PSAL-POSTECH/ONNXim) — common structure, features, modelling limits
- Throwaway Python timing models — predicted cycle counts

### Tertiary (LOW confidence)
- Background knowledge on skew formulas and other NPU simulators' failure modes — not verified

---
*Research completed: 2026-12-23*
*Ready for roadmap: yes*
