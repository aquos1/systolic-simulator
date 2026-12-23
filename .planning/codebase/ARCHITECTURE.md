<!-- refreshed: 2026-12-23 -->
# Architecture

**Analysis Date:** 2026-12-23

`sim_npu` is a C++17 cycle-approximate simulator of an 8x8 output-stationary systolic array computing `C = A x B`, with a mocked DRAM, two SRAM banks and a DMA engine. `DESIGN.md` is the behavioral spec.

**Implementation status:** the supporting modules (config, matrix, tiling, state, invariants, check, trace, report) are implemented and `sim_tests` passes. The tick loop is **not implemented**: `src/main.cpp:30` prints `Tick loop:      not implemented yet` and exits 0.

## System Overview

```text
┌─────────────────────────────────────────────────────────────┐
│                        Entry Points                          │
├──────────────────────────────┬──────────────────────────────┤
│  CLI `sim_npu`               │  Test runner `sim_tests`     │
│  `src/main.cpp`              │  `tests/test_main.cpp`       │
└──────────────┬───────────────┴──────────────┬───────────────┘
               │                              │
               ▼                              ▼
┌─────────────────────────────────────────────────────────────┐
│                  `sim_lib` (static library)                  │
├──────────────┬──────────────────────────────────────────────┤
│ Setup        │ `src/config.cpp`  `src/matrix.cpp`           │
│              │ `src/tiles.cpp`   `src/state.cpp`            │
├──────────────┼──────────────────────────────────────────────┤
│ Simulation   │ Tick loop: not implemented (`DESIGN.md`)     │
├──────────────┼──────────────────────────────────────────────┤
│ Verification │ `src/invariants.cpp`  `src/check.cpp`        │
├──────────────┼──────────────────────────────────────────────┤
│ Output       │ `src/trace.cpp`  `src/report.cpp`            │
└──────────────┴──────────────────────┬───────────────────────┘
                                      │
                                      ▼
┌─────────────────────────────────────────────────────────────┐
│  Shared data model: `include/sim/types.hpp`                  │
│  Outputs: stdout report, Chrome/Perfetto trace JSON          │
└─────────────────────────────────────────────────────────────┘
```

## Component Responsibilities

| Component | Responsibility | File |
|-----------|----------------|------|
| Data model | All plain structs, enums, tile/cycle constants, DMA timing formula | `include/sim/types.hpp` |
| Config | CLI parsing, `validate_config`, help text | `src/config.cpp` |
| Matrix | Row-major matrix allocation and access, deterministic fill, golden `reference_matmul`, `make_dram` | `src/matrix.cpp` |
| Tiles | Tile shape, linear index <-> `TileCoord`, A/B tile extraction, C tile writeback | `src/tiles.cpp` |
| State | `SimState` aggregate and its validated factory `make_state` | `include/sim/state.hpp`, `src/state.cpp` |
| Invariants | Per-tick and end-of-run consistency checks | `src/invariants.cpp` |
| Golden check | Compare computed C against `reference_matmul` within `abs_tol` | `src/check.cpp` |
| Trace | `TraceWriter`: collect events on DMA/MAC/STALL tracks, serialize to JSON | `src/trace.cpp` |
| Report | Stdout config summary and stats report | `src/report.cpp` |
| CLI wiring | Parse, build inputs and state, print summary, map errors to exit codes | `src/main.cpp` |

## Pattern Overview

**Overall:** Data-oriented simulator core: passive structs in one aggregate (`SimState`), operated on by free functions in namespace `sim`, built as a library with a thin CLI shell.

**Key Characteristics:**
- Keep state in plain structs with default member initializers (`include/sim/types.hpp`). Keep behavior in free functions. `TraceWriter` (`include/sim/trace.hpp`) is the only class with private state.
- Pass `SimState`, `SimConfig` and matrices explicitly. The library has no singletons or mutable globals.
- Separate timing from math: cycle costs come from constants and formulas in `types.hpp`; tile data moves through `src/tiles.cpp`.
- Verify the simulated result against an independent triple-loop reference (`src/matrix.cpp:43`).
- One module = one header in `include/sim/` + one source in `src/`.

## Layers

Dependencies point downward only.

**Data model:**
- Purpose: Shared vocabulary and hardware constants
- Location: `include/sim/types.hpp`
- Contains: `BankState`, `TileCoord`, `SimConfig`, `DmaSlot`, `BufferBank`, `SystolicGrid`, `Stats`, `Matrix`, `Dram`, `TileShape`, `ScheduleCursor`, `CheckResult`, `SimResult`, constants, `dma_ticks`
- Depends on: Standard library only
- Used by: Every module except `trace`

**Leaf modules:**
- Purpose: Independent utilities
- Location: `src/config.cpp`, `src/matrix.cpp`, `src/trace.cpp`, `src/report.cpp`
- Contains: Parsing/validation, matrix ops, trace serialization, text output
- Depends on: Data model (`trace` is self-contained)
- Used by: State, verification, CLI, tests

**Composed modules:**
- Purpose: Operations built on matrix access
- Location: `src/tiles.cpp`, `src/check.cpp`
- Depends on: `sim/matrix.hpp`
- Used by: `src/state.cpp` (tiles), tests; both are inputs to the tick loop

**State:**
- Purpose: Assemble a ready-to-run simulation
- Location: `include/sim/state.hpp`, `src/state.cpp`
- Depends on: `config`, `matrix`, `tiles`
- Used by: `invariants`, `src/main.cpp`, tests

**Invariants:**
- Purpose: Assert `SimState` consistency
- Location: `include/sim/invariants.hpp`, `src/invariants.cpp`
- Depends on: `state`
- Used by: `src/main.cpp`, tests; the tick loop calls it every iteration

**CLI:**
- Purpose: Process entry, exception boundary
- Location: `src/main.cpp`
- Depends on: `config`, `matrix`, `state`, `invariants`, `report`
- Used by: User

## Data Flow

### Primary Request Path (implemented)

1. `parse_cli` builds `SimConfig` and runs `validate_config` (`src/main.cpp:11`, `src/config.cpp:77`)
2. `make_matrix` + `fill_deterministic` create A (m x k) and B (k x n) (`src/main.cpp:23-25`)
3. `make_state` validates config and shapes, copies A/B into `Dram`, zeroes C, sizes banks and `acc`, sets `schedule.total_tiles` (`src/main.cpp:26`, `src/state.cpp:11`)
4. `assert_tick_invariants` checks the initial state (`src/main.cpp:27`)
5. `print_config_summary`, the "not implemented" line and the trace path go to stdout (`src/main.cpp:29-31`)

`print_report`, `check_against_reference`, `TraceWriter`, `extract_a_tile`, `extract_b_tile` and `write_c_tile` are not called by `src/main.cpp`. Tests cover all of them except `print_report`.

### Tick Loop Contract (specified in `DESIGN.md`, not implemented)

Run these steps in this exact order on every iteration of `while (!state.done)`:

1. **Complete DMA:** if `dma.busy`, decrement `dma.ticks_left`. At 0: set the target bank `READY`, add `dma.bytes_in_flight` to `stats.bytes_from_dram`, **increment `state.completed_dma_transfers`** (required by `src/invariants.cpp:27`), clear `dma.busy`.
2. **Prefetch:** if `!dma.busy` and `schedule.next_prefetch < schedule.total_tiles`, pick an `EMPTY` bank (with `!double_buffer`, only while the grid is idle). Set it `LOADING`, fill `a_tile`/`b_tile`, set `dma.ticks_left = dma_ticks(config)` and `dma.bytes_in_flight = kTileBytes`.
3. **Dispatch:** if the grid is idle, find the `READY` bank holding tile `schedule.next_compute`. Set it `COMPUTING`, set `grid.busy`, `grid.active_buf_id`, `grid.cycles_remaining = kMacCycles`.
4. **Step or stall:** charge the tick to exactly one bucket:
   - grid computing: `active_mac_cycles++`; at `cycles_remaining == 0` accumulate `A_tile x B_tile` into `grid.acc`
   - last `k_tile` of an `(m_tile, n_tile)`: drain for `kDrainCycles` using `grid.draining` / `grid.drain_remaining`, `drain_cycles++`, then `write_c_tile`
   - else if `dma.busy` and a bank is `LOADING`: `stall_dram_wait++`
   - else: `stall_sram_full++`, or set `done` when all tiles are finished and drained
5. **Trace and advance:** record DMA/MAC/STALL events at `state.cycle`, advance `cycle`, `stats.total_cycles++`.

After the loop: `check_against_reference(state.dram.c, state.dram.a, state.dram.b, config.abs_tol)` -> `check_finished_invariants` -> `TraceWriter::write_file(config.trace_path)` -> `print_report`.

**Bank lifecycle:**

```text
EMPTY --prefetch--> LOADING --DMA done--> READY --dispatch--> COMPUTING --MAC (+drain) done--> EMPTY
```

A bank stays `COMPUTING` while `grid.draining` is true; `check_tick_invariants` treats `busy || draining` as an active grid (`src/invariants.cpp:61-70`). Treat "grid idle" as `!busy && !draining` in steps 2 and 3.

**State Management:**
- All mutable simulation state lives in one `SimState` value: `config`, `dram`, `banks[2]`, `dma`, `grid`, `stats`, `schedule`, `cycle`, `completed_dma_transfers`, `done` (`include/sim/state.hpp`).
- `ScheduleCursor` holds independent prefetch and compute cursors over one linear tile order.
- Tile order is `m` (outer), `n`, `k` (inner) (`src/tiles.cpp:30-42`), so all `k_tile` passes for one output tile are consecutive and share `grid.acc`.
- `write_c_tile` overwrites C (no `+=`). Accumulate across all `k_tile` in `grid.acc`, write once, then zero `acc`.

## Key Abstractions

**SimState:**
- Purpose: Complete snapshot of the simulated machine
- Examples: `include/sim/state.hpp`, `src/state.cpp`
- Pattern: Aggregate struct with a validating factory. Construct it only through `make_state` so vectors are sized to `kTileElems`.

**BankState / BufferBank:**
- Purpose: One SRAM staging buffer holding an A tile and a B tile
- Examples: `include/sim/types.hpp`
- Pattern: Explicit four-state machine; transitions happen only in tick steps 1-4

**TileCoord / TileShape:**
- Purpose: Identify an 8x8x8 unit of work
- Examples: `src/tiles.cpp`
- Pattern: Value types with a bijection to a linear schedule index

**Timing model:**
- Purpose: Cycle costs
- Examples: `include/sim/types.hpp:97-112`
- Pattern: `inline constexpr` constants (`kTileDim`=8, `kTileElems`=64, `kTileBytes`=512, `kMacCycles`=8, `kDrainCycles`=8, `kBankCount`=2) and `dma_ticks = dram_latency + ceil(kTileBytes / bw)` (28 with defaults). `kTileBytes` covers both A and B tiles. C writeback has no DRAM transfer cost; only drain cycles.

**TraceWriter:**
- Purpose: Chrome/Perfetto trace builder
- Examples: `include/sim/trace.hpp`, `src/trace.cpp`
- Pattern: In-memory event list, serialized once. `TraceTrack` maps to `pid` (DMA=1, MAC=2, STALL=3), `tid` is 0. The constructor emits `process_name`/`thread_name` metadata. Use `add_complete` or `begin_span`/`end_span` with integer cycle timestamps.

**Result structs:**
- Purpose: Return outcomes as values
- Examples: `ParseResult` (`include/sim/config.hpp`), `InvariantResult` (`include/sim/invariants.hpp`), `CheckResult` and `SimResult` (`include/sim/types.hpp`)
- Pattern: `ok`/`pass` flag plus detail. `SimResult` `{Stats, CheckResult}` is declared and has no user; use it as the tick loop's return type.

## Entry Points

**CLI:**
- Location: `src/main.cpp`
- Triggers: `./build/sim_npu [flags]`
- Responsibilities: Exit 0 on help/success; exit 1 on parse error or caught `std::exception`

**Test runner:**
- Location: `tests/test_main.cpp`
- Triggers: `./build/sim_tests` or `ctest --test-dir build`
- Responsibilities: Call each `test_*()` function, exit 1 if `g_test_fails != 0`

## Architectural Constraints

- **Threading:** Single-threaded tick loop. No multi-threading or OS concurrency (`DESIGN.md` non-goal). DMA/MAC overlap is modeled by state, not threads.
- **Determinism:** Identical CLI input must give byte-identical `Stats` and trace JSON. No RNG, wall-clock time or unordered iteration; inputs come from `fill_deterministic`.
- **Accounting:** `total_cycles == active_mac_cycles + drain_cycles + stall_dram_wait + stall_sram_full` (`src/invariants.cpp:92-98`).
- **Global state:** None in `sim_lib`. `inline int g_test_fails` in `tests/test_harness.hpp` is test-only.
- **Circular imports:** None.
- **Dimensions:** `m`, `k`, `n` are positive multiples of 8 (`src/config.cpp:40-60`). No partial-tile padding.
- **Dependencies:** C++17 standard library only, extensions off (`CMakeLists.txt`).
- **Scope:** No RTL/timing synthesis, SRAM sub-bank conflicts, bus arbitration, or neural-net graphs/activations (`DESIGN.md` non-goals).

## Anti-Patterns

### Assert Message That Never Prints

**What happens:** `assert(result.ok && result.error.c_str());` (`src/invariants.cpp:105`). `c_str()` is always non-null, and `assert` prints only the expression text.
**Why it's wrong:** A tick-invariant failure does not report which invariant broke.
**Do this instead:** Write `result.error` to `std::cerr` (or throw `std::logic_error(result.error)`) before aborting. Tests should call `check_tick_invariants` and inspect `InvariantResult`, as `tests/test_invariants.cpp` does.

### Repeating Tile Dimensions as Literals

**What happens:** `8`/`64` appear in messages and output strings in `src/config.cpp:46`, `src/tiles.cpp:12` and `src/report.cpp:11`.
**Why it's wrong:** These strings drift from `SystolicGrid::kDim` if the dimension changes.
**Do this instead:** Use `kTileDim` / `kTileElems` / `kTileBytes` from `include/sim/types.hpp` in all logic, as `src/tiles.cpp:44-81` does.

## Error Handling

**Strategy:** Result values for expected user errors; exceptions for precondition and I/O failures; `assert` for internal invariants. `src/main.cpp` is the single catch site.

**Patterns:**
- `validate_config` returns an empty string when valid; `parse_cli` stores it in `ParseResult::error`.
- `make_state`, `make_matrix`, `reference_matmul`, `check_against_reference` and `write_c_tile` throw `std::invalid_argument`.
- `TraceWriter::write_file` throws `std::runtime_error` when the file cannot be opened.
- `matrix_at`, `extract_a_tile` and `extract_b_tile` do no bounds checking; pass valid coordinates.
- `assert_tick_invariants` is a no-op under `NDEBUG`. The local build sets no `CMAKE_BUILD_TYPE`, so asserts are active.

## Cross-Cutting Concerns

**Logging:** No logging framework. Report text goes to a caller-supplied `std::ostream&` (`src/report.cpp`); errors go to `std::cerr` in `src/main.cpp`. Timeline data goes to `TraceWriter`.
**Validation:** `validate_config` is applied in both `parse_cli` and `make_state`.
**Authentication:** Not applicable (local CLI).

---

*Architecture analysis: 2026-12-23*
