# Phase 1: Spec Lock and Correctness Guardrails - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-23
**Phase:** 1-Spec Lock and Correctness Guardrails
**Areas discussed:** Tick rules in DESIGN.md

---

## Gray area selection

| Option | Description | Selected |
|--------|-------------|----------|
| Tick rules in DESIGN.md | DMA timing, single-buffer prefetch, bank release, drain, termination | ✓ |
| Golden tolerance | abs-tol only vs fixed rel_tol vs --rel-tol flag | |
| CLI input caps | Upper bounds for m/k/n, dram-latency, dram-bw | |
| Build safety defaults | CMake 3.20, -ffp-contract=off, sanitizers | |

**User's choice:** Tick rules in DESIGN.md only

---

## Tick rules in DESIGN.md

### Rule set

| Option | Description | Selected |
|--------|-------------|----------|
| Adopt the research table | DMA timing, single-buffer prefetch, bank release every k_tile, 8 drain ticks, stop after last working tick | ✓ |
| Minimal patch | Keep current tick text and add missing sentences | |
| You decide | Lock whatever makes the five-step loop deterministic | |

**User's choice:** Adopt the research table

### Same-tick dispatch

| Option | Description | Selected |
|--------|-------------|----------|
| Yes, same tick | Complete DMA first, then dispatch a newly READY bank on that tick | ✓ |
| No, wait until the next tick | READY bank sits unused for one cycle | |
| You decide | | |

**User's choice:** Yes, same tick

### Prefetch during drain

| Option | Description | Selected |
|--------|-------------|----------|
| Double-buffer yes, single-buffer no | Free bank may load during drain; single-buffer waits until EMPTY | ✓ |
| Never prefetch during drain | Both modes wait until drain finishes | |
| You decide | | |

**User's choice:** Double-buffer: yes, prefetch during drain. Single-buffer: no.

### DESIGN.md edit

| Option | Description | Selected |
|--------|-------------|----------|
| Replace the Tick Order section | Rewrite the five steps and keep a short semantics table | ✓ |
| Add a table only | Keep current tick text; table overrides conflicts | |
| You decide | | |

**User's choice:** Replace the Tick Order section

**Notes:** User chose "Done with tick rules" after four questions, then "I'm ready for context".

---

## Claude's Discretion

- Golden tolerance policy
- Exact CLI input caps
- Phase 1 build-safety defaults

## Deferred Ideas

None
