# Roadmap: sim_npu

## Overview

The scaffold already has state, tiles, invariants, the golden check, the trace writer and the report formatter. What is missing is the tick engine. The roadmap runs in four sequential layers: lock the tick rules and close the guardrail holes, build the tick engine against exact cycle counts, connect it to the trace, report and exit code, then write a demo walkthrough from a passing build.

## Phases

**Phase Numbering:**
- Integer phases (1, 2, 3): Planned milestone work
- Decimal phases (2.1, 2.2): Urgent insertions (marked with INSERTED)

Decimal phases appear between their surrounding integers in numeric order.

- [ ] **Phase 1: Spec Lock and Correctness Guardrails** - Unambiguous tick rules in `DESIGN.md`, a golden check that can fail, and bounded CLI inputs
- [ ] **Phase 2: Tick Engine and Cycle Oracles** - Deterministic tick loop that produces a correct `C` and exact cycle buckets in both buffer modes
- [ ] **Phase 3: Trace, Report and CLI Finish** - `sim_npu` prints the stdout report, writes a Perfetto trace and returns a meaningful exit code
- [ ] **Phase 4: Demo Walkthrough** - Tested build, run and Perfetto walkthrough comparing DRAM-bound and balanced settings

## Phase Details

### Phase 1: Spec Lock and Correctness Guardrails
**Goal**: The tick rules are written down without ambiguity, and bad data or bad input cannot pass unnoticed
**Depends on**: Nothing (first phase)
**Requirements**: CHK-02, TRC-03
**Success Criteria** (what must be TRUE):
  1. User can run `ctest --test-dir build` and see tests proving that the golden check does not PASS a `C` that contains NaN or Inf, is empty, or has the wrong size
  2. User gets an error message and a non-zero exit code for overflow-prone or out-of-range inputs (including integers that do not fit in `int` and a negative or non-finite `--abs-tol`), with no silent truncation
  3. User can set `m`, `k`, `n`, DRAM latency, DRAM bandwidth, buffering, trace path and tolerance to valid values and see them accepted
  4. User can read `DESIGN.md` and find exactly one rule each for DMA timing, prefetch in both buffer modes, bank release after every `k_tile`, drain, cycle attribution, termination and golden tolerance
**Notes**: Choose the input caps and whether `rel_tol` is a constant or a flag. Research also recommends `-ffp-contract=off`, an opt-in ASan/UBSan build and CMake 3.20 here.
**Plans**: 3 plans

Plans:
- [ ] 01-01-PLAN.md — Rewrite DESIGN.md: five-step tick rules (D-01 to D-04), semantics table, worked example, golden check rule, input bounds
- [ ] 01-02-PLAN.md — Golden check returns FAIL on NaN, Inf, empty or wrong-size `C`; add `kRelTol = 1e-5`
- [ ] 01-03-PLAN.md — Range-checked CLI integers, input caps, finite `--abs-tol`; CMake 3.20, `-ffp-contract=off`, `SIM_SANITIZE`

### Phase 2: Tick Engine and Cycle Oracles
**Goal**: A deterministic tick-loop run computes a correct `C` and charges every cycle to exactly one bucket
**Depends on**: Phase 1
**Requirements**: SIM-01, SIM-02, SIM-03, SIM-04, SIM-05, SIM-06, CHK-01, CHK-03, ACC-01, ACC-02, ACC-04, TRC-05
**Success Criteria** (what must be TRUE):
  1. User can run the tests and see the engine's `C`, computed only from SRAM bank copies, PASS against the independent `reference_matmul` for square, non-square, fast-DRAM (`--k 24 --dram-latency 1 --dram-bw 512`) and `n >= 128` cases, and FAIL when a `k_tile` is dropped
  2. User can see tests assert hand-derived cycle counts: at default DRAM settings 8x8x8 takes 44 cycles (8 MAC, 8 drain, 28 DRAM wait, 0 SRAM stall), 8x16x8 takes 72 double-buffered and 80 single, and 64x64x64 takes 14352 and 18944
  3. User can toggle double buffering and both modes finish, including `k > 8`; with it off, no tick overlaps DMA with MAC or drain; every output tile ends with 8 drain ticks that hold the bank before `C` is written from `acc`
  4. In every run `total_cycles == active_mac_cycles + drain_cycles + stall_dram_wait + stall_sram_full`, and `bytes_from_dram` equals 512 times the completed transfers
  5. A broken invariant, checked each tick and again after termination, or a loop that does not terminate, stops the run with a message naming the failed rule, including in release builds
**Notes**: Bring up in order: 8x8x8, then `k = 16`, then 64x64x64, then non-square and fast-DRAM cases. The cycle counts assume the Phase 1 rules; re-derive them if a rule changes.
**Plans**: TBD

### Phase 3: Trace, Report and CLI Finish
**Goal**: Running `sim_npu` shows whether `C` is correct and where the cycles went, in stdout and in Perfetto
**Depends on**: Phase 2
**Requirements**: CHK-04, ACC-03, TRC-01, TRC-02, TRC-04, TRC-06
**Success Criteria** (what must be TRUE):
  1. User can run `sim_npu` and see the `DESIGN.md` stdout report, with cycle buckets, bytes from DMA, golden check result and trace path
  2. User gets exit code 0 on a passing run and a non-zero exit code when the golden check or an invariant fails
  3. User can open `out.json` in ui.perfetto.dev and see DMA, MAC and STALL lanes as coalesced intervals, with tile coordinates in the slice names
  4. User can run the same command twice and get byte-identical stats and trace JSON
  5. Summed trace durations for MAC, drain and stall equal the matching `Stats` counters
**Plans**: TBD

### Phase 4: Demo Walkthrough
**Goal**: The user can demo the finished simulator and explain what its numbers mean
**Depends on**: Phase 3
**Requirements**: DEMO-01
**Success Criteria** (what must be TRUE):
  1. User can follow the walkthrough to build, pass the tests, run the simulator and open the trace in Perfetto
  2. User can compare double buffering on and off at the default settings and at `--dram-latency 4 --dram-bw 128`, and the quoted numbers match what the simulator prints
  3. User can explain from the walkthrough why the default run is DRAM-bound, why `Stall SRAM` is 0, and what the model leaves out
**Plans**: TBD

## Progress

**Execution Order:**
Phases execute in numeric order: 1 → 2 → 3 → 4

| Phase | Plans Complete | Status | Completed |
|-------|----------------|--------|-----------|
| 1. Spec Lock and Correctness Guardrails | 0/3 | Planned | - |
| 2. Tick Engine and Cycle Oracles | 0/TBD | Not started | - |
| 3. Trace, Report and CLI Finish | 0/TBD | Not started | - |
| 4. Demo Walkthrough | 0/TBD | Not started | - |
