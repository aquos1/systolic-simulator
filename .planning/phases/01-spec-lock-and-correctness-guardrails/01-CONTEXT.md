# Phase 1: Spec Lock and Correctness Guardrails - Context

**Gathered:** 2026-12-23
**Status:** Ready for planning

<domain>
## Phase Boundary

Lock unambiguous tick rules in `DESIGN.md`, make the golden check fail on NaN, Inf, empty, or wrong-size `C`, and reject overflow-prone CLI inputs. This phase does not implement the five-step tick loop; that is Phase 2.

</domain>

<decisions>
## Implementation Decisions

### Tick rules in DESIGN.md
- **D-01:** Adopt the research semantics table as the locked tick rules: DMA issued on tick T, first decrement on T+1, dispatchable on T+`dma_ticks`; single-buffer prefetch only when all banks are `EMPTY` and the grid is neither busy nor draining; dispatch requires `!busy && !draining` and a `READY` bank whose tile equals `next_compute`; after a non-final `k_tile`, release the bank and keep `acc`; after the last `k_tile`, start drain and keep the bank `COMPUTING`; on the last drain tick, write `C`, zero `acc`, and release the bank; attribute each tick as MAC, else drain, else DRAM wait, else SRAM full; decide `done` after counting the tick's work so no empty final tick is counted.
- **D-02:** A bank that becomes `READY` when DMA completes may be dispatched on that same tick. Tick order stays complete DMA, then prefetch, then dispatch.
- **D-03:** With double buffering, DMA may prefetch the next tile while the grid is draining. With `--no-double-buffer`, prefetch waits until drain finishes and the bank is `EMPTY`.
- **D-04:** Replace the `DESIGN.md` Tick Order section so the five steps state these rules directly, and keep a short semantics table next to them. Do not leave the old tick text in place with an overriding table.

### Claude's Discretion
- Golden tolerance policy (`rel_tol` as a constant vs `--rel-tol` flag), exact CLI caps for `m`/`k`/`n`/latency/bandwidth, and Phase 1 build-safety defaults (CMake 3.20, `-ffp-contract=off`, sanitizers) were not discussed. Planner may choose within ROADMAP.md, REQUIREMENTS.md, and research recommendations.

</decisions>

<canonical_refs>
## Canonical References

**Downstream agents MUST read these before planning or implementing.**

### Spec and product
- `DESIGN.md` — Current behavioral spec, including the Tick Order section this phase replaces
- `.planning/PROJECT.md` — Core value, locked modeling choices, and known v1 defects
- `.planning/REQUIREMENTS.md` — CHK-02 and TRC-03 for this phase; SIM/CHK/ACC requirements that the locked tick rules must support
- `.planning/ROADMAP.md` — Phase 1 goal, success criteria, and notes

### Research and known defects
- `.planning/research/SUMMARY.md` — Semantics table adopted in D-01, pitfalls, and cycle-oracle assumptions
- `.planning/codebase/CONCERNS.md` — Golden-check NaN/size bugs, CLI overflow, and DESIGN.md tick defects
- `.planning/codebase/ARCHITECTURE.md` — Tick-loop contract, bank lifecycle, and drain fields already present in types

</canonical_refs>

<code_context>
## Existing Code Insights

### Reusable Assets
- `src/check.cpp` `check_against_reference`: current golden check; Phase 1 must make NaN, Inf, empty, and size mismatch fail
- `src/config.cpp` `parse_int` / `validate_config`: current CLI parsing; Phase 1 must reject overflow-prone and non-finite inputs
- `include/sim/types.hpp`: already has `draining` / `drain_remaining`, `kMacCycles`, `kDrainCycles`, and `dma_ticks`
- `src/invariants.cpp`: already treats `busy || draining` as an active grid
- `tests/test_check.cpp` and `tests/test_config.cpp`: existing harness for the new guardrail tests

### Established Patterns
- One module = one header in `include/sim/` plus one source in `src/`
- Result values for user errors; exceptions for precondition failures
- Custom `CHECK` harness; no third-party test framework
- `m`, `k`, and `n` must be positive multiples of 8

### Integration Points
- `DESIGN.md` Tick Order is the spec Phase 2 will implement
- `validate_config` is applied in both `parse_cli` and `make_state`
- Golden check is called after the tick loop in later phases; Phase 1 only hardens the checker and its tests

</code_context>

<specifics>
## Specific Ideas

- User adopted the research semantics table rather than a minimal patch of the current DESIGN.md tick text
- Same-tick dispatch after DMA completion is required so tiles do not pay an extra idle cycle
- Double-buffer prefetch during drain is allowed; single-buffer prefetch is not

</specifics>

<deferred>
## Deferred Ideas

None — discussion stayed within phase scope. Golden tolerance, CLI caps, and build-safety defaults were left undiscussed rather than deferred to another phase.

</deferred>

---

*Phase: 1-Spec Lock and Correctness Guardrails*
*Context gathered: 2026-12-23*
