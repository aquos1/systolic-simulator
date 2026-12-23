# sim_npu

## What This Is

`sim_npu` is a C++17 cycle-approximate simulator of an 8x8 output-stationary systolic array computing `C = A x B`. It is for learning how DRAM, SRAM double-buffering, and a discrete tick loop interact, and for practicing C++ in a simulator setting.

The finished v1 run answers two questions: did the array compute the right `C`, and where did the cycles go (MAC, drain, DRAM wait, or SRAM stall). After tests pass, the project also includes a walkthrough of how to run and demo the simulator.

## Core Value

A deterministic tick-loop run must produce a correct `C` and an honest cycle breakdown that can be inspected in stdout and Perfetto.

## Requirements

### Validated

- ✓ CLI parsing, defaults, and multiple-of-8 validation for `m`, `k`, and `n` — existing
- ✓ DRAM-resident matrices, deterministic `A`/`B` fill, and naive `reference_matmul` — existing
- ✓ 8x8 tile extract/write helpers and linearized output-stationary tile order — existing
- ✓ `SimState` factory with two SRAM banks, DMA slot, grid accumulators, and stats — existing
- ✓ Debug/tick invariant checks for bank overlap, DMA/grid ids, and byte accounting — existing
- ✓ Chrome/Perfetto trace writer API with DMA, MAC, and STALL tracks — existing
- ✓ Stdout report formatter matching the DESIGN.md contract — existing
- ✓ Unit tests for CLI, tiles, matmul, trace JSON shape, and invariant rejection — existing

### Active

- [ ] Implement the five-step tick loop: complete DMA, prefetch, dispatch, step/stall/drain, emit trace and advance
- [ ] Fill `Stats`, write completed `C` tiles from grid accumulators, and emit `out.json`
- [ ] Print the DESIGN.md stdout contract after a real run, including golden check PASS/FAIL
- [ ] Keep single-threaded deterministic execution; identical CLI commands produce identical stats and traces
- [ ] Enforce DESIGN.md invariants on every run: math correctness, no silent overlap, accounting identity, bounds and lifecycle
- [ ] Fix the golden check so NaN or empty `C` cannot PASS
- [ ] Fix `--no-double-buffer` so DMA cannot overlap compute
- [ ] Make the golden comparison robust when summation order differs at `n >= 128`
- [ ] After tests pass, document and walk through how to build, run, and demo the simulator, including Perfetto

### Out of Scope

- Real RTL, Verilog, synthesis, or clock-tree timing — DESIGN.md non-goal; this is a cycle-approximate learning model
- Multi-threading or OS-level concurrency — the tick loop stays single-threaded and deterministic
- SRAM sub-bank conflicts or bus arbitration — explicitly excluded from v1
- Arbitrary neural-net graphs, fusions, activations, or KV-cache layouts — only `C = A x B`
- Partial tiles or non-multiples of 8 — v1 requires `m`, `k`, and `n` to be multiples of 8
- C writeback DMA — drain cycles write `C` from `grid.acc`; no second DMA path

## Context

The repo already contains the scaffold described in `DESIGN.md` and mapped in `.planning/codebase/`. `src/main.cpp` currently parses flags, builds state, and exits with `Tick loop: not implemented yet`. The next work is the tick loop that fills stats, `C`, and `out.json`.

Known issues to fix in v1, from the codebase map:
- Golden check currently PASSes NaN or empty `C`
- DESIGN.md tick order can overlap DMA with compute when double buffering is off
- Absolute tolerance can fail correct results at `n >= 128` if summation order differs
- Drain occupies real ticks in the implemented types (`draining` / `drain_remaining`) so accounting can add up; DESIGN.md tick text should stay consistent with that

Locked modeling choices from earlier design:
- `m`, `k`, `n` must be positive multiples of 8
- C writeback is drain-only
- Output-stationary schedule: for each `(m_tile, n_tile)`, stream `k_tile`
- Drain length is 8 cycles, matching the 8x8 grid

## Constraints

- **Tech stack**: C++17, CMake, CTest, no third-party libraries — matches the existing scaffold and learning goal
- **Determinism**: Single-threaded tick loop — required so stats and traces are byte-for-byte repeatable
- **Compatibility**: Chrome Trace / Perfetto JSON with integer cycle timestamps — required so `out.json` can be opened in ui.perfetto.dev
- **Correctness**: Simulated `C` must match `reference_matmul` within the configured tolerance, after the NaN and large-`n` check fixes

## Key Decisions

| Decision | Rationale | Outcome |
|----------|-----------|---------|
| Finish DESIGN.md v1 on the existing scaffold | Structs, CLI, tiles, tracing, and tests already exist | — Pending |
| Require multiples of 8 | Avoids partial-tile DMA and MAC edge cases in v1 | — Pending |
| Drain-only C writeback | DESIGN.md drain accounting without a second DMA engine | — Pending |
| Fix NaN check, single-buffer overlap, and large-n tolerance in v1 | User chose to fix these while finishing the tick loop | — Pending |
| Demo walkthrough after tests pass | User wants to know how to run and demo the simulator | — Pending |

## Evolution

This document evolves at phase transitions and milestone boundaries.

**After each phase transition** (via `/gsd-transition`):
1. Requirements invalidated? → Move to Out of Scope with reason
2. Requirements validated? → Move to Validated with phase reference
3. New requirements emerged? → Add to Active
4. Decisions to log? → Add to Key Decisions
5. "What This Is" still accurate? → Update if drifted

**After each milestone** (via `/gsd:complete-milestone`):
1. Full review of all sections
2. Core Value check — still the right priority?
3. Audit Out of Scope — reasons still valid?
4. Update Context with current state

---
*Last updated: 2026-12-23 after initialization*
