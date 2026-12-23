# External Integrations

**Analysis Date:** 2026-12-23

## APIs & External Services

**Network services:**
- None. No sockets, HTTP clients, SDKs, or subprocess calls in `src/`, `include/`, or `tests/`
  - SDK/Client: Not applicable
  - Auth: Not applicable

**Trace visualization (file-based, offline):**
- Perfetto UI (`ui.perfetto.dev`) / Chrome tracing - The user opens the trace JSON file by hand; the program never contacts either
  - SDK/Client: None. In-repo writer `sim::TraceWriter` (`include/sim/trace.hpp`, `src/trace.cpp`)
  - Auth: None

## Trace File Contract

This is the only external-facing data format. Follow it when emitting events.

**Envelope:**
```json
{"displayTimeUnit":"ns","traceEvents":[ ... ]}
```

**Tracks** (`TraceTrack` in `include/sim/trace.hpp`; the value is the `pid`, `tid` is always 0):

| Track | pid | Content per `DESIGN.md` |
|-------|-----|-------------------------|
| `DMA` | 1 | Active transfers |
| `MAC` | 2 | Active compute ticks |
| `STALL` | 3 | `DRAM_WAIT` and `SRAM_FULL` intervals |

**Writer API:**
```cpp
sim::TraceWriter writer;  // emits process_name / thread_name metadata
writer.add_complete(sim::TraceTrack::Dma, "load", /*ts=*/0, /*dur=*/28);  // ph "X"
writer.begin_span(sim::TraceTrack::Mac, "tile", 28);                      // ph "B"
writer.end_span(sim::TraceTrack::Mac, "tile", 36);                        // ph "E"
writer.write_file(config.trace_path);  // throws std::runtime_error on open failure
```

**Rules:**
- Pass integer cycle counts for `ts` and `dur`
- Output must be byte-for-byte identical across runs with the same CLI arguments (`DESIGN.md` determinism invariant). Do not add wall-clock timestamps, addresses, or random IDs
- `json_escape` in `src/trace.cpp` handles only backslash, double quote, and newline. Keep event names free of other control characters

**Status:** `tests/test_trace.cpp` exercises `TraceWriter` through `to_json()`. `src/main.cpp` does not call it, so running `sim_npu` writes no trace file.

## Data Storage

**Databases:**
- None
  - Connection: Not applicable
  - Client: Not applicable

**File Storage:**
- Local filesystem only. The sole program write is the trace file at `--trace <path>` (default `out.json`, relative to the working directory)
- The program reads no input files; `fill_deterministic` in `src/matrix.cpp` generates matrices A and B

**Simulated memory (in-process, not an integration):**
- DRAM: `Dram` struct holding A, B, C (`include/sim/types.hpp`, built by `make_dram` in `src/matrix.cpp`)
- SRAM: two `BufferBank` objects in `SimState` (`include/sim/state.hpp`, initialized in `src/state.cpp`)
- DMA timing: `dma_ticks` (`include/sim/types.hpp`)

**Caching:**
- None

## Authentication & Identity

**Auth Provider:**
- None
  - Implementation: Not applicable

## Monitoring & Observability

**Error Tracking:**
- None

**Logs:**
- `stdout` for the run summary and help; `stderr` for errors prefixed `error: ` (`src/main.cpp`)
- Exit code 0 on success or `--help`, 1 on parse or runtime error
- The full stats report format is implemented in `print_report` (`src/report.cpp`) and specified in `DESIGN.md`
- Test failures print `file:line CHECK failed: expr` to `stderr` (`tests/test_harness.hpp`)

## CI/CD & Deployment

**Hosting:**
- None

**CI Pipeline:**
- None (no `.github/` or other CI config). Run `ctest` locally
- Git repository on branch `master` with no commits

## Environment Configuration

**Required env vars:**
- None

**Secrets location:**
- Not applicable. No `.env` or credential files present

## Webhooks & Callbacks

**Incoming:**
- None

**Outgoing:**
- None

---

*Integration audit: 2026-12-23*
