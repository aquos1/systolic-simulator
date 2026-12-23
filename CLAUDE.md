<!-- GSD:project-start source:PROJECT.md -->
## Project

**sim_npu**

`sim_npu` is a C++17 cycle-approximate simulator of an 8x8 output-stationary systolic array computing `C = A x B`. It is for learning how DRAM, SRAM double-buffering, and a discrete tick loop interact, and for practicing C++ in a simulator setting.

The finished v1 run answers two questions: did the array compute the right `C`, and where did the cycles go (MAC, drain, DRAM wait, or SRAM stall). After tests pass, the project also includes a walkthrough of how to run and demo the simulator.

**Core Value:** A deterministic tick-loop run must produce a correct `C` and an honest cycle breakdown that can be inspected in stdout and Perfetto.

### Constraints

- **Tech stack**: C++17, CMake, CTest, no third-party libraries — matches the existing scaffold and learning goal
- **Determinism**: Single-threaded tick loop — required so stats and traces are byte-for-byte repeatable
- **Compatibility**: Chrome Trace / Perfetto JSON with integer cycle timestamps — required so `out.json` can be opened in ui.perfetto.dev
- **Correctness**: Simulated `C` must match `reference_matmul` within the configured tolerance, after the NaN and large-`n` check fixes
<!-- GSD:project-end -->

<!-- GSD:stack-start source:codebase/STACK.md -->
## Technology Stack

## Languages
- C++17 (ISO, compiler extensions OFF) - All simulator code in `src/`, public headers in `include/sim/`, tests in `tests/`
- CMake script - Build definition in `CMakeLists.txt`
- Markdown - Design specification in `DESIGN.md`
## Runtime
- Native single-process CLI binary (`sim_npu`), single-threaded
- Links only `libc++` and `libSystem` on macOS
- Local host: macOS (Darwin 23.5.0), arm64
- None. No Conan, vcpkg, `FetchContent`, or git submodules
- Lockfile: Not applicable
## Frameworks
- C++ standard library only - No application framework
- Custom in-repo harness (`tests/test_harness.hpp`) - `CHECK(cond)` macro and global failure counter `g_test_fails`; no GoogleTest or Catch2
- CTest (ships with CMake) - Runs the single registered test `sim_tests`
- CMake, minimum 3.16 (`CMakeLists.txt`); 4.5.2 installed at `/opt/homebrew/bin/cmake`
- Unix Makefiles generator, GNU Make 3.81
- AppleClang 16.0.0 (`/usr/bin/c++`)
- Formatter/linter: Not detected (no `.clang-format` or `.clang-tidy`)
## Key Dependencies
- None third-party. The C++ standard library headers in use are:
- Hand-written JSON serializer (`src/trace.cpp`) - Use `TraceWriter` for trace output; do not add a JSON library
- Hand-written CLI parser (`src/config.cpp`) - Add new flags to `parse_cli`, `print_help`, and `validate_config`
## Configuration
- CLI flags only. No environment variables and no config files
- Defaults live in `SimConfig` (`include/sim/types.hpp`); parsing and validation live in `src/config.cpp`
| Flag | Default | Constraint |
|------|---------|------------|
| `--m`, `--k`, `--n` | 64 | Positive multiple of 8 |
| `--dram-latency` | 20 | Positive |
| `--dram-bw` (bytes/tick) | 64 | Positive |
| `--double-buffer` / `--no-double-buffer` | ON | - |
| `--trace <path>` | `out.json` | Non-empty |
| `--abs-tol` | 1e-3 | Non-negative |
| `--help`, `-h` | - | - |
- Hardware constants are compile-time, in `include/sim/types.hpp`: `kTileDim` = 8, `kTileElems` = 64, `kTileBytes` = 512, `kMacCycles` = 8, `kDrainCycles` = 8, `kBankCount` = 2
- `CMakeLists.txt` - Three targets:
- Source files are listed explicitly. Add each new `.cpp` to `add_library(sim_lib ...)` or `add_executable(sim_tests ...)`
- Warnings on all targets: `-Wall -Wextra -Wpedantic` (not `-Werror`). Apply the same to any new target
- `CMAKE_BUILD_TYPE` is empty in `build/CMakeCache.txt`, so `NDEBUG` is undefined and `assert_tick_invariants` (`src/invariants.cpp`) is active. A `Release` build compiles it out
## Platform Requirements
- C++17 compiler and CMake 3.16+
- Compile options are GCC/Clang style; MSVC is not configured
- `build/` is the out-of-source build directory. No `.gitignore` exists, so exclude `build/` when staging files
- Not applicable. Local educational simulator run from the command line; no install rules or packaging in `CMakeLists.txt`
## Implementation Status
- `src/main.cpp` parses the CLI, builds matrices and `SimState`, checks invariants once, and prints `Tick loop:      not implemented yet`
- The tick loop specified in `DESIGN.md` is absent
- `TraceWriter` (`src/trace.cpp`), `print_report` (`src/report.cpp`), and `check_against_reference` (`src/check.cpp`) exist in `sim_lib` but `src/main.cpp` does not call them
<!-- GSD:stack-end -->

<!-- GSD:conventions-start source:CONVENTIONS.md -->
## Conventions

## Naming Patterns
- `snake_case` with `.hpp` / `.cpp`: `include/sim/invariants.hpp`, `src/invariants.cpp`
- One header per module in `include/sim/`, matched by one `.cpp` in `src/`
- `include/sim/types.hpp` is header-only: shared data structs, constants, small `inline` helpers
- Tests: `tests/test_<module>.cpp`
- `snake_case`, verb-first: `make_state`, `parse_cli`, `validate_config`, `extract_a_tile`, `write_c_tile`
- Prefixes in use: `make_` (construct and return), `check_` (return a result), `assert_` (abort in debug), `print_` (write to `std::ostream&`)
- Index conversions read `x_from_y` / `x_index`: `tile_from_index`, `tile_index` (`src/tiles.cpp`)
- `snake_case` for locals, parameters, and struct fields: `ticks_left`, `bytes_in_flight`
- Private class members take a trailing underscore: `events_` (`include/sim/trace.hpp`)
- Public struct fields take no suffix
- Matrix/tile dimensions use `m`, `k`, `n`; coordinates use `m_tile`, `k_tile`, `n_tile`
- Put units in the name: `dram_bw_bytes_per_tick`, `cycles_remaining`, `stall_dram_wait`
- Test failure counter is the only `g_` global: `g_test_fails` (`tests/test_harness.hpp`)
- `PascalCase` for structs, classes, enums: `SimConfig`, `BufferBank`, `TraceWriter`
- Result structs end in `Result`: `ParseResult`, `CheckResult`, `InvariantResult`, `SimResult`
- Use `enum class`. Enumerator casing has two styles: `BankState::EMPTY` (UPPER_CASE, as written in `DESIGN.md`) and `TraceTrack::Dma` (PascalCase). Match the enum you extend; use PascalCase for a new enum.
- Constants: `kPascalCase` with `inline constexpr` in headers: `kTileDim`, `kTileElems`, `kBankCount` (`include/sim/types.hpp`)
## Code Style
- No formatter config (`.clang-format` not detected); match by hand
- 2-space indent, no tabs, Google-like layout
- 80-column target (a few lines in `src/matrix.cpp`, `src/config.cpp`, `tests/test_tiles.cpp` run slightly over)
- Opening brace on the same line; braces on every `if` / `for` body, including one-liners
- `&` and `*` bind to the type: `const Matrix& a`, `char* end`
- `case` labels indented one level inside `switch`
- Close namespaces with `}  // namespace sim` (two spaces before `//`)
- No linter config (`.clang-tidy` not detected)
- Compiler warnings are the lint gate: `-Wall -Wextra -Wpedantic` on all three targets. Keep the build warning-free. `-Werror` is not set.
- Add the same `target_compile_options` line to any new target in `CMakeLists.txt`
- Dimensions, tile coordinates, and tick countdowns are `int`
- Cycle and byte counters are `uint64_t`; trace timestamps are `int64_t` (written without `std::`)
- Matrix data and accumulators are `float`; CLI tolerance is `double`
- Cast explicitly with `static_cast`, especially `static_cast<size_t>(...)` when indexing containers. No C-style casts.
- Mark locals `const` when they are not reassigned
- Spell out types; `auto` appears only for the lambda in `src/config.cpp`
## Import Organization
#include "sim/state.hpp"
#include "sim/config.hpp"
#include "sim/matrix.hpp"
#include "sim/tiles.hpp"
#include <stdexcept>
- Include project headers as `"sim/<name>.hpp"`; `include/` is a PUBLIC include directory of `sim_lib`
- Prefer `<iosfwd>` in headers that only name stream types (`include/sim/config.hpp`, `include/sim/report.hpp`)
- No `using namespace`; qualify as `sim::` outside the namespace (`src/main.cpp`, `tests/`)
## Error Handling
- `validate_config()` returns an error `std::string`; empty means valid
- `parse_cli()` returns `ParseResult { ok, help, config, error }`
- `std::invalid_argument` for bad shapes or config (`src/state.cpp`, `src/matrix.cpp`, `src/check.cpp`, `src/tiles.cpp`)
- `std::runtime_error` for I/O failure (`TraceWriter::write_file` in `src/trace.cpp`)
- Add new invariants to `check_tick_invariants()` or `check_finished_invariants()` so tests can inspect them without aborting
- `assert_tick_invariants()` wraps the tick check in `assert`, compiled out under `NDEBUG`. Its `assert(result.ok && result.error.c_str())` does not print the error text; call `check_tick_invariants()` to read the message.
- Catch `const std::exception&`, print `error: <what>` to `std::cerr`, return `1`
- Parse failures print the error plus help to `std::cerr`, return `1`; `--help` returns `0`
- `matrix_at()` (`src/matrix.cpp`), `extract_a_tile()` / `extract_b_tile()` (`src/tiles.cpp`) do no bounds checking
- `parse_int()` (`src/config.cpp`) narrows `long` to `int` without a range check (`--m 4294967304` is accepted as `8`). Range-check before narrowing in any new numeric parser.
## Logging
- Printing functions take `std::ostream& out` (`print_help`, `print_report`, `print_config_summary`); only `src/main.cpp` passes `std::cout` / `std::cerr`
- Do not print from `sim_lib` internals
- The stdout report format is a contract defined under "Stdout Contract" in `DESIGN.md`; labels are column-aligned in `src/report.cpp`. Change both together.
- Simulation timeline data goes through `TraceWriter` (`include/sim/trace.hpp`), not stdout
## Comments
- Sparingly. State units, layout, or allowed values as trailing comments on fields:
- Document a function's contract above its declaration in the header (`include/sim/state.hpp`, `include/sim/config.hpp`)
- Show the expected numbers for hand-computed test data (`tests/test_check.cpp`)
- Not applicable. No Doxygen blocks; plain `//` only.
## Function Design
- Inputs by `const T&`; scalars by value
- Outputs that reuse a buffer by non-const reference, placed last: `extract_a_tile(a, tile, out)`
- Mutated targets by non-const reference, placed first: `write_c_tile(c, tile, acc)`, `fill_deterministic(a, b)`
- No raw owning pointers, no `new` / `delete`
- Return structs by value (`SimState`, `TileShape`, `CheckResult`)
- Never return bare `bool` for a failure that needs explanation; use a result struct or error string
## Module Design
- Headers start with `#pragma once` and declare only the public API
- File-local helpers go in an anonymous namespace inside `namespace sim`:
- Plain data is a `struct` with in-class default initializers on every scalar field; use `class` only when state is encapsulated (`TraceWriter`)
- Put shared structs in `include/sim/types.hpp`; keep module-specific result structs in that module's header
## Simulator Rules (from `DESIGN.md`)
- Single-threaded and deterministic: no threads, clocks, or randomness. Use `fill_deterministic()` for data.
- The tick loop follows the "Tick Order" sequence exactly (complete DMA, prefetch, dispatch, step or stall, trace and advance)
- Each cycle lands in exactly one bucket of `Stats`
- Derive sizes and timing from the constants and helpers in `include/sim/types.hpp` (`kTileBytes`, `kMacCycles`, `dma_ticks()`); do not repeat literals. Existing message strings and `print_help()` hardcode `8` / `64`.
- All mutable run state belongs in `SimState` (`include/sim/state.hpp`); no mutable globals in `sim_lib`
- Register every new `.cpp` in `CMakeLists.txt` (sources are listed explicitly, not globbed)
<!-- GSD:conventions-end -->

<!-- GSD:architecture-start source:ARCHITECTURE.md -->
## Architecture

## System Overview
```text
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
- Keep state in plain structs with default member initializers (`include/sim/types.hpp`). Keep behavior in free functions. `TraceWriter` (`include/sim/trace.hpp`) is the only class with private state.
- Pass `SimState`, `SimConfig` and matrices explicitly. The library has no singletons or mutable globals.
- Separate timing from math: cycle costs come from constants and formulas in `types.hpp`; tile data moves through `src/tiles.cpp`.
- Verify the simulated result against an independent triple-loop reference (`src/matrix.cpp:43`).
- One module = one header in `include/sim/` + one source in `src/`.
## Layers
- Purpose: Shared vocabulary and hardware constants
- Location: `include/sim/types.hpp`
- Contains: `BankState`, `TileCoord`, `SimConfig`, `DmaSlot`, `BufferBank`, `SystolicGrid`, `Stats`, `Matrix`, `Dram`, `TileShape`, `ScheduleCursor`, `CheckResult`, `SimResult`, constants, `dma_ticks`
- Depends on: Standard library only
- Used by: Every module except `trace`
- Purpose: Independent utilities
- Location: `src/config.cpp`, `src/matrix.cpp`, `src/trace.cpp`, `src/report.cpp`
- Contains: Parsing/validation, matrix ops, trace serialization, text output
- Depends on: Data model (`trace` is self-contained)
- Used by: State, verification, CLI, tests
- Purpose: Operations built on matrix access
- Location: `src/tiles.cpp`, `src/check.cpp`
- Depends on: `sim/matrix.hpp`
- Used by: `src/state.cpp` (tiles), tests; both are inputs to the tick loop
- Purpose: Assemble a ready-to-run simulation
- Location: `include/sim/state.hpp`, `src/state.cpp`
- Depends on: `config`, `matrix`, `tiles`
- Used by: `invariants`, `src/main.cpp`, tests
- Purpose: Assert `SimState` consistency
- Location: `include/sim/invariants.hpp`, `src/invariants.cpp`
- Depends on: `state`
- Used by: `src/main.cpp`, tests; the tick loop calls it every iteration
- Purpose: Process entry, exception boundary
- Location: `src/main.cpp`
- Depends on: `config`, `matrix`, `state`, `invariants`, `report`
- Used by: User
## Data Flow
### Primary Request Path (implemented)
### Tick Loop Contract (specified in `DESIGN.md`, not implemented)
```text
```
- All mutable simulation state lives in one `SimState` value: `config`, `dram`, `banks[2]`, `dma`, `grid`, `stats`, `schedule`, `cycle`, `completed_dma_transfers`, `done` (`include/sim/state.hpp`).
- `ScheduleCursor` holds independent prefetch and compute cursors over one linear tile order.
- Tile order is `m` (outer), `n`, `k` (inner) (`src/tiles.cpp:30-42`), so all `k_tile` passes for one output tile are consecutive and share `grid.acc`.
- `write_c_tile` overwrites C (no `+=`). Accumulate across all `k_tile` in `grid.acc`, write once, then zero `acc`.
## Key Abstractions
- Purpose: Complete snapshot of the simulated machine
- Examples: `include/sim/state.hpp`, `src/state.cpp`
- Pattern: Aggregate struct with a validating factory. Construct it only through `make_state` so vectors are sized to `kTileElems`.
- Purpose: One SRAM staging buffer holding an A tile and a B tile
- Examples: `include/sim/types.hpp`
- Pattern: Explicit four-state machine; transitions happen only in tick steps 1-4
- Purpose: Identify an 8x8x8 unit of work
- Examples: `src/tiles.cpp`
- Pattern: Value types with a bijection to a linear schedule index
- Purpose: Cycle costs
- Examples: `include/sim/types.hpp:97-112`
- Pattern: `inline constexpr` constants (`kTileDim`=8, `kTileElems`=64, `kTileBytes`=512, `kMacCycles`=8, `kDrainCycles`=8, `kBankCount`=2) and `dma_ticks = dram_latency + ceil(kTileBytes / bw)` (28 with defaults). `kTileBytes` covers both A and B tiles. C writeback has no DRAM transfer cost; only drain cycles.
- Purpose: Chrome/Perfetto trace builder
- Examples: `include/sim/trace.hpp`, `src/trace.cpp`
- Pattern: In-memory event list, serialized once. `TraceTrack` maps to `pid` (DMA=1, MAC=2, STALL=3), `tid` is 0. The constructor emits `process_name`/`thread_name` metadata. Use `add_complete` or `begin_span`/`end_span` with integer cycle timestamps.
- Purpose: Return outcomes as values
- Examples: `ParseResult` (`include/sim/config.hpp`), `InvariantResult` (`include/sim/invariants.hpp`), `CheckResult` and `SimResult` (`include/sim/types.hpp`)
- Pattern: `ok`/`pass` flag plus detail. `SimResult` `{Stats, CheckResult}` is declared and has no user; use it as the tick loop's return type.
## Entry Points
- Location: `src/main.cpp`
- Triggers: `./build/sim_npu [flags]`
- Responsibilities: Exit 0 on help/success; exit 1 on parse error or caught `std::exception`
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
### Repeating Tile Dimensions as Literals
## Error Handling
- `validate_config` returns an empty string when valid; `parse_cli` stores it in `ParseResult::error`.
- `make_state`, `make_matrix`, `reference_matmul`, `check_against_reference` and `write_c_tile` throw `std::invalid_argument`.
- `TraceWriter::write_file` throws `std::runtime_error` when the file cannot be opened.
- `matrix_at`, `extract_a_tile` and `extract_b_tile` do no bounds checking; pass valid coordinates.
- `assert_tick_invariants` is a no-op under `NDEBUG`. The local build sets no `CMAKE_BUILD_TYPE`, so asserts are active.
## Cross-Cutting Concerns
<!-- GSD:architecture-end -->

<!-- GSD:skills-start source:skills/ -->
## Project Skills

No project skills found. Add skills to any of: `.claude/skills/`, `.agents/skills/`, `.cursor/skills/`, `.github/skills/`, or `.codex/skills/` with a `SKILL.md` index file.
<!-- GSD:skills-end -->

<!-- GSD:workflow-start source:GSD defaults -->
## GSD Workflow Enforcement

Before using Edit, Write, or other file-changing tools, start work through a GSD command so planning artifacts and execution context stay in sync.

Use these entry points:
- `/gsd-quick` for small fixes, doc updates, and ad-hoc tasks
- `/gsd-debug` for investigation and bug fixing
- `/gsd-execute-phase` for planned phase work

Do not make direct repo edits outside a GSD workflow unless the user explicitly asks to bypass it.
<!-- GSD:workflow-end -->



<!-- GSD:profile-start -->
## Developer Profile

> Profile not yet configured. Run `/gsd-profile-user` to generate your developer profile.
> This section is managed by `generate-claude-profile` -- do not edit manually.
<!-- GSD:profile-end -->
