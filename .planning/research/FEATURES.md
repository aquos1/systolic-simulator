# Feature Research

**Domain:** Cycle-approximate NPU / systolic-array matmul simulator (learning and portfolio C++ project)
**Researched:** 2026-12-23
**Confidence:** MEDIUM overall. HIGH for trace format and repo facts. MEDIUM for the ecosystem comparison (official READMEs and source). The predicted cycle counts come from a model written for this research, not from the C++ code.

"User" here means the author, plus anyone watching the demo or reviewing the code.

## Feature Landscape

### Table Stakes (Users Expect These)

Without these the simulator cannot answer "is `C` right?" and "where did the cycles go?".

| Feature | Why Expected | Complexity | Status | Notes |
|---------|--------------|------------|--------|-------|
| T1. Deterministic tick loop with a fixed step order | It is the simulator | HIGH | To build | Complete DMA, prefetch, dispatch, step/stall/drain, trace and advance. Return `SimResult` from a library function so tests can call it. |
| T2. DMA latency + bandwidth model | Minimum memory model that creates a memory wait | LOW | Formula exists | `latency + ceil(512 / bw)`, one transfer in flight. |
| T3. Two-bank lifecycle and double-buffer toggle | Overlap of load and compute is the lesson | MEDIUM | Types exist | Release the bank after every `k_tile`, not only the last (spec gap). |
| T4. `--no-double-buffer` with zero DMA/MAC overlap | A baseline that overlaps gives a false comparison | LOW | To build (spec defect) | Prefetch only when both banks are `EMPTY` and the grid is neither busy nor draining. |
| T5. Functional compute on the simulated data path | A timing model that never computes `C` cannot be checked | MEDIUM | Tile helpers exist | Operands come from SRAM bank copies, not from DRAM. |
| T6. Drain as real ticks | Accounting must add up | LOW | Types exist | 8 ticks on the last `k_tile`; bank stays `COMPUTING`; dispatch blocked. |
| T7. Golden check against an independent reference, printed PASS/FAIL | Standard practice (Gemmini tests compare to a CPU matmul) | LOW | Exists, has bugs | Fail on NaN/Inf and on `data.size()` mismatch. |
| T8. Golden check that stays valid at `n >= 128` | Otherwise correct runs FAIL | LOW | To build | Add one product at a time into `acc`, `k` ascending, which is the reference order. Also add a relative tolerance term if other orders must pass. |
| T9. Non-zero exit code on golden or invariant failure | Scripts and CI need it (Gemmini tests `exit(1)` on mismatch) | LOW | To build | `main` currently exits 0 without simulating. |
| T10. Exclusive cycle buckets with enforced identity | "Honest breakdown" means each tick is counted exactly once | LOW | Check exists | `total == mac + drain + dram + sram`. Decide `done` before counting a tick. |
| T11. Bytes-moved accounting | Every comparable tool reports memory traffic or bandwidth | LOW | To build | `512 x completed transfers`. |
| T12. Stdout report matching DESIGN.md | The primary answer surface | LOW | Formatter exists | Keep the contract as written. |
| T13. Invariants checked each tick and at end | Catches silent overlap and lifecycle bugs | LOW | Mostly exists | Print which rule failed. At end require idle DMA/grid, empty banks, transfers == tile count. |
| T14. Byte-identical repeat runs | Required by DESIGN.md; makes regressions diffable | LOW | To build (test) | Test stats and trace JSON from two runs. |
| T15. Valid trace JSON with DMA, MAC, STALL lanes | Required by DESIGN.md | LOW | Writer exists | One `ph:"X"` event per contiguous interval, not per cycle. Put drain on the MAC lane as a separate slice named `drain`. |
| T16. CLI knobs for size, latency, bandwidth, buffering, trace path | Without knobs there is nothing to explore | LOW | Exists | Add upper bounds (overflow defects in CONCERNS.md). |

### Differentiators (Competitive Advantage)

Not expected of a toy simulator. They make this one credible and demo well.

| Feature | Value Proposition | Complexity | When | Notes |
|---------|-------------------|------------|------|-------|
| D1. Perfetto timeline that shows overlap directly | SCALE-Sim's documented outputs are CSV reports and access traces; a visual timeline explains double buffering at a glance | LOW | v1 (DESIGN.md requires it) | Overlaps with T15; the difference is a readable picture. |
| D2. Hand-derived expected cycle counts as tests | Proves the timing model, not only the math | LOW | v1 | Formulas under "Expected v1 Behavior". |
| D3. Trace totals reconcile with `Stats` | Shows stdout and Perfetto cannot disagree | LOW | v1 | Sum of `dur` per lane/name equals the matching counter. |
| D4. Tile coordinates in slice names | Lets you follow one tile from DMA to MAC | LOW | v1 | `TraceEvent` has no general `args`, so encode in `name`. |
| D5. Demo walkthrough with a memory-bound and a compute-bound run | Teaches when double buffering matters | LOW | v1 (after tests) | Default vs `--dram-latency 1 --dram-bw 512`, each with buffering on and off. |
| D6. Overlap ("hidden DMA") cycle count | One number for what double buffering bought | LOW | v1.x | Gemmini has combined counters such as `MAIN_LD_EX_CYCLES`. Changes the stdout contract. |
| D7. Parameter sweep to CSV | Shows the crossover from DRAM-bound to compute-bound | LOW | v1.x | A shell script over the CLI is enough. |
| D8. Counter tracks (bank state, DMA bytes) | Richer Perfetto view | MEDIUM | v1.x | Needs `ph:"C"` and `args` support in `TraceWriter`. |
| D9. Skewed operand fill/drain timing | Closer to a real array (SCALE-Sim skews OS operand demand) | MEDIUM | v2 | Changes every expected cycle count. |
| D10. Weight-stationary mode or parametric array size | Dataflow comparison, as SCALE-Sim and Gemmini offer | HIGH | v2+ | Only after v1 is trusted. |

### Anti-Features (Commonly Requested, Often Problematic)

| Feature | Why Requested | Why Problematic | Alternative |
|---------|---------------|-----------------|-------------|
| Per-PE register / RTL-like modeling | Feels more accurate | Large effort, no change to the two v1 answers | Tile-level MAC with a fixed 8 ticks |
| Ramulator-style DRAM (banks, rows, channels) | ONNXim and SCALE-Sim v3 have it | Third-party dependency, obscures the lesson | Latency + bandwidth formula |
| SRAM sub-bank conflicts, bus arbitration, NoC | Real chips have them | Explicit non-goal | Two whole banks |
| Multiple outstanding or pipelined DMA | Would hide per-tile latency | Breaks the single `DmaSlot` and the simple stall rule | One transfer at a time; state this in the demo |
| Separate C writeback DMA | Realism | Second DMA path, new contention rules | Drain ticks write `C` from `acc` |
| ONNX/PyTorch frontends, layers, activations | SCALE-Sim, STONNE, ONNXim accept models | Explicit non-goal | `C = A x B` only |
| Energy and area estimates | STONNE and SCALE-Sim v3 report them | No calibration data, so numbers would be invented | Cycles and bytes only |
| Sparsity, multi-core, schedulers, mappers | Research-simulator features | Each is its own project | Defer indefinitely |
| Partial tiles / padding | Arbitrary sizes | Edge cases across DMA, MAC and writeback | Require multiples of 8 |
| Tile reuse across `n_tile` / SRAM caching | Fewer bytes moved | Changes byte accounting and schedule | Reload A and B for every tile |
| Multithreading | "Concurrency" between DMA and MAC | Destroys determinism | Overlap is state in one loop |
| One trace event per cycle | DESIGN.md step 5 reads that way | Trace grows with cycle count | Coalesced intervals |
| Contriving a non-zero `Stall SRAM` | The report has the line | Would falsify the breakdown | Print 0 and explain why |

## Feature Dependencies

```
T16 CLI ──> T2 DMA model ──> T1 tick loop
T3 bank lifecycle ─────────> T1
                              ├──> T4 single-buffer rule
                              ├──> T6 drain ──> T5 compute + C writeback
                              │                   └──> T7 golden ──> T8 large-n ──> T9 exit code
                              ├──> T10 buckets ──> T11 bytes ──> T12 report
                              │         └──> D2 expected-count tests, D6 overlap, D7 sweep
                              ├──> T13 invariants
                              └──> T15 trace ──> D1, D3 (also needs T10), D4, D8

T14 determinism requires T12 + T15
D5 walkthrough requires T4 + T12 + T15 and passing tests
D9 skew model conflicts with D2 expected counts (rewrite them together)
```

### Dependency Notes

- **T6 before T5 is finished:** `C` is written at the end of drain, so the golden check cannot pass until drain and `acc` reset work.
- **T10 before T15:** trace intervals should come from the same per-tick classification as the counters. Two separate classifications will drift.
- **T4 before D5:** the demo comparison is wrong until the single-buffer overlap defect is fixed.
- **T7 fixes are independent of T1:** NaN and size checks can land first.

## Expected v1 Behavior

### Conventions

| Area | Convention | Confidence |
|------|------------|------------|
| Tick loop | Fixed phase order; a result produced in an early phase is visible to later phases in the same tick. A transfer started at tick `t` with duration `D` completes at `t + D`. | HIGH (DESIGN.md) |
| Dispatch tick | Counts as the first MAC tick | HIGH (follows from step order) |
| Cycle buckets | Attributed from the grid's point of view. DMA activity hidden behind MAC is not a stall. | HIGH |
| Golden check | Compare the whole `C` after the run; report max error | HIGH (existing code) |
| Trace time | Chrome trace `ts`/`dur` are microseconds, so 1 cycle displays as 1 µs. `displayTimeUnit: "ns"` does not rescale. | HIGH (spec) |
| Trace slices | Slices on one track must nest or not overlap; Perfetto moves violations to an overflow track | HIGH (Perfetto docs) |

### `Stall SRAM` will be 0

Prefetch and dispatch run before classification, so an idle grid with unfinished work always has a bank `LOADING`. A full-SRAM condition blocks the DMA engine, not the grid. Do not write a requirement or test that expects a non-zero value.

### Predicted counts (64x64x64, 512 tile transfers)

Assumptions: tile order `m, n, k`; non-final bank released at end of MAC; bank held through drain; single-buffer rule as in T4; termination tick not counted. Produced by a throwaway Python model of these rules. **MEDIUM confidence**: use as a cross-check, and re-derive if any assumption changes.

| Config | DMA ticks | Total | MAC | Drain | Stall DRAM | Stall SRAM |
|--------|-----------|-------|-----|-------|------------|------------|
| Default, double-buffer ON | 28 | 14352 | 4096 (28.5%) | 512 | 9744 | 0 |
| Default, OFF | 28 | 18944 | 4096 (21.6%) | 512 | 14336 | 0 |
| `--dram-latency 1 --dram-bw 512`, ON | 2 | 4610 | 4096 | 512 | 2 | 0 |
| `--dram-latency 1 --dram-bw 512`, OFF | 2 | 5632 | 4096 | 512 | 1024 | 0 |
| 8x8x8, either mode | 28 | 44 | 8 | 8 | 28 | 0 |

Bytes from DMA for 64x64x64: 262144 in every configuration.

Closed forms for tests (`T` = tile count, `D` = DMA ticks, `R` = total drain ticks; matched the model for `m`, `k` in {8,16,64}, `n` in {8,24,64}, `D` from 2 to 79):
- OFF: `total = T * (D + 8) + R`
- ON with `D >= 16`: `total = T * D + 16`
- ON with `D <= 8`: `total = D + 8 * T + R`

The default run is DRAM-bound, so double buffering gives about 1.32x, not 2x. The demo should say so.

## MVP Definition

### Launch With (v1)

- [ ] T1-T6: tick loop, DMA, banks, single-buffer rule, compute, drain
- [ ] T7-T9: golden check fixes and failure exit code
- [ ] T10-T13: accounting, bytes, report, invariants
- [ ] T14-T16: determinism test, trace, input bounds
- [ ] D1-D4: readable timeline, expected-count tests, reconciliation, tile names
- [ ] D5: build/run/demo walkthrough, after tests pass

### Add After Validation (v1.x)

- [ ] D6 overlap counter: if the demo needs a number beside the picture
- [ ] D7 sweep script: when comparing configs by hand gets tedious
- [ ] D8 counter tracks: if bank state is hard to read from slices

### Future Consideration (v2+)

- [ ] D9 skew timing: invalidates v1 expected counts
- [ ] D10 weight-stationary / parametric array: large restructure

## Feature Prioritization Matrix

| Feature | User Value | Implementation Cost | Priority |
|---------|------------|---------------------|----------|
| Tick loop with bank/DMA/drain (T1-T6) | HIGH | HIGH | P1 |
| Golden check fixes and exit code (T7-T9) | HIGH | LOW | P1 |
| Accounting, report, invariants (T10-T13) | HIGH | LOW | P1 |
| Trace, determinism, bounds (T14-T16) | HIGH | LOW | P1 |
| Expected-count and reconciliation tests (D2, D3) | HIGH | LOW | P1 |
| Timeline readability (D1, D4) | MEDIUM | LOW | P1 |
| Demo walkthrough (D5) | HIGH | LOW | P1 |
| Overlap counter, sweep (D6, D7) | MEDIUM | LOW | P2 |
| Counter tracks (D8) | LOW | MEDIUM | P3 |
| Skew, weight-stationary (D9, D10) | MEDIUM | HIGH | P3 |

## Competitor Feature Analysis

| Feature | SCALE-Sim | STONNE / ONNXim | Gemmini | Our Approach |
|---------|-----------|-----------------|---------|--------------|
| Scope | GEMM/conv systolic model (Python) | Cycle-level DNN accelerators (C++) | RTL generator + Spike functional model | One 8x8 OS matmul |
| Memory model | Double-buffered SRAM, user bandwidth, optional Ramulator | ONNXim: Ramulator + NoC | Scratchpad, DMA, L2/DRAM in SoC | Latency + bandwidth, two banks |
| Cycle report | Total, stall, utilization, mapping efficiency, bandwidth | STONNE: performance, utilization, accesses, energy, area | Hardware perf counters including DMA wait and active cycles | Exclusive buckets with identity |
| Correctness | Cycles validated against RTL; no output check listed | STONNE runs real tensor values through framework front ends | Test programs compare with CPU matmul, PASS/MISMATCH | Golden check on every run |
| Timeline | SRAM/DRAM access logs | Not listed in README | Not listed in README | Perfetto JSON |

"Not listed" means absent from the README read, not proven absent.

## Sources

- [SCALE-Sim README](https://github.com/scalesim-project/SCALE-Sim) and `simulator.py`, `single_layer_sim.py`, `compute/systolic_compute_os.py` (MEDIUM)
- [STONNE README](https://github.com/stonne-simulator/stonne) (MEDIUM)
- [ONNXim README](https://github.com/PSAL-POSTECH/ONNXim) (MEDIUM)
- [Gemmini README](https://github.com/ucb-bar/gemmini), [`gemmini_counter.h`](https://github.com/ucb-bar/gemmini-rocc-tests/blob/dev/include/gemmini_counter.h), [`tiled_matmul_ws.c`](https://github.com/ucb-bar/gemmini-rocc-tests/blob/dev/bareMetalC/tiled_matmul_ws.c) (MEDIUM)
- [Trace Event Format](https://docs.google.com/document/d/1CvAClvFfyA5R-PhYUmn5OOQtYMH4h6I0nSsKchNAySU/preview) (HIGH)
- [Perfetto: other trace formats](https://perfetto.dev/docs/getting-started/other-formats) (HIGH)
- Project: `DESIGN.md`, `.planning/PROJECT.md`, `.planning/codebase/ARCHITECTURE.md`, `.planning/codebase/CONCERNS.md`, `include/sim/types.hpp`, `src/` (HIGH)

---
*Feature research for: cycle-approximate systolic matmul simulator*
*Researched: 2026-12-23*
