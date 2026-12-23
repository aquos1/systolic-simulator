# Requirements: sim_npu

**Defined:** 2026-12-23
**Core Value:** A deterministic tick-loop run must produce a correct `C` and an honest cycle breakdown that can be inspected in stdout and Perfetto.

## v1 Requirements

Requirements for initial release. Each maps to roadmap phases.

### Simulation

- [ ] **SIM-01**: User can run a deterministic five-step tick loop that completes DMA, prefetches, dispatches, steps or records a stall, then traces and advances
- [ ] **SIM-02**: User can model DRAM with a fixed latency plus bandwidth formula and one transfer in flight
- [ ] **SIM-03**: User can toggle double buffering across two SRAM banks, with the bank released after every `k_tile`
- [ ] **SIM-04**: User can run `--no-double-buffer` with zero overlap between DMA and MAC or drain
- [ ] **SIM-05**: User can compute `C` from SRAM bank copies of `A` and `B`, not by reading DRAM during MAC
- [ ] **SIM-06**: User can observe drain as 8 real ticks after the last `k_tile`, with the bank held until drain finishes and `C` written from `acc`

### Correctness

- [ ] **CHK-01**: User can see a golden check PASS or FAIL against independent `reference_matmul`
- [ ] **CHK-02**: User can have the golden check FAIL on NaN, Inf, or a size mismatch in `C`
- [ ] **CHK-03**: User can get a valid golden check at `n >= 128` by matching reference summation order, with a relative tolerance for residual float error
- [ ] **CHK-04**: User can get a non-zero process exit code when the golden check or an invariant fails

### Accounting

- [ ] **ACC-01**: User can see exclusive cycle buckets where `total_cycles == active_mac_cycles + drain_cycles + stall_dram_wait + stall_sram_full`
- [ ] **ACC-02**: User can see `bytes_from_dram` equal 512 times the number of completed DMA transfers
- [ ] **ACC-03**: User can see the DESIGN.md stdout report after a completed run
- [ ] **ACC-04**: User can have tick invariants checked every cycle and end-of-run invariants after termination, with the failing rule reported

### Trace and CLI

- [ ] **TRC-01**: User can run the same CLI command twice and get byte-identical stats and trace JSON
- [ ] **TRC-02**: User can open `out.json` in Perfetto and see DMA, MAC, and STALL lanes as coalesced intervals
- [ ] **TRC-03**: User can set matrix size, DRAM latency, DRAM bandwidth, buffering, trace path, and tolerance, with bounds that reject overflow-prone inputs
- [ ] **TRC-04**: User can read tile coordinates in trace slice names
- [ ] **TRC-05**: User can rely on tests that assert hand-derived cycle counts for small and default configurations
- [ ] **TRC-06**: User can see summed trace durations reconcile with the matching `Stats` counters

### Demo

- [ ] **DEMO-01**: User can follow a walkthrough, after tests pass, that builds, runs, and opens the trace, comparing default DRAM-bound settings with `--dram-latency 4 --dram-bw 128`

## v2 Requirements

Deferred to future release. Tracked but not in current roadmap.

### Analysis

- **ANL-01**: User can see an overlap or hidden-DMA cycle count
- **ANL-02**: User can sweep parameters to CSV
- **ANL-03**: User can view counter tracks for bank state and DMA bytes in Perfetto

### Model fidelity

- **MDL-01**: User can model skewed operand fill and drain timing
- **MDL-02**: User can switch to weight-stationary mode or a parametric array size

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
|---------|--------|
| Real RTL, Verilog, synthesis, clock-tree timing | DESIGN.md non-goal; v1 is cycle-approximate |
| Multi-threading or OS concurrency | Would break determinism |
| SRAM sub-bank conflicts or bus arbitration | DESIGN.md non-goal |
| Neural-net graphs, fusions, activations, KV-cache | Only `C = A x B` |
| Partial tiles or non-multiples of 8 | Edge cases across DMA, MAC, and writeback |
| C writeback DMA | Drain writes `C` from `acc` |
| Per-PE or detailed DRAM models | Obscures the two v1 questions |
| Multiple outstanding DMA transfers | Breaks the single DMA slot |
| Energy or area estimates | No calibration data |
| One trace event per cycle | Trace would grow with cycle count |
| Contriving a non-zero Stall SRAM | Tick order makes SRAM stall 0; print 0 and explain |

## Traceability

Which phases cover which requirements. Updated during roadmap creation.

| Requirement | Phase | Status |
|-------------|-------|--------|
| SIM-01 | Phase 2 | Pending |
| SIM-02 | Phase 2 | Pending |
| SIM-03 | Phase 2 | Pending |
| SIM-04 | Phase 2 | Pending |
| SIM-05 | Phase 2 | Pending |
| SIM-06 | Phase 2 | Pending |
| CHK-01 | Phase 2 | Pending |
| CHK-02 | Phase 1 | Pending |
| CHK-03 | Phase 2 | Pending |
| CHK-04 | Phase 3 | Pending |
| ACC-01 | Phase 2 | Pending |
| ACC-02 | Phase 2 | Pending |
| ACC-03 | Phase 3 | Pending |
| ACC-04 | Phase 2 | Pending |
| TRC-01 | Phase 3 | Pending |
| TRC-02 | Phase 3 | Pending |
| TRC-03 | Phase 1 | Pending |
| TRC-04 | Phase 3 | Pending |
| TRC-05 | Phase 2 | Pending |
| TRC-06 | Phase 3 | Pending |
| DEMO-01 | Phase 4 | Pending |

**Coverage:**
- v1 requirements: 21 total
- Mapped to phases: 21
- Unmapped: 0

---
*Requirements defined: 2026-12-23*
*Last updated: 2026-12-23 after roadmap creation*
