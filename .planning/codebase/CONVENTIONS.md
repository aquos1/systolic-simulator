# Coding Conventions

**Analysis Date:** 2026-12-23

C++17 project (`CMakeLists.txt`, extensions off). Everything lives in `namespace sim`. The design contract is `DESIGN.md`.

## Naming Patterns

**Files:**
- `snake_case` with `.hpp` / `.cpp`: `include/sim/invariants.hpp`, `src/invariants.cpp`
- One header per module in `include/sim/`, matched by one `.cpp` in `src/`
- `include/sim/types.hpp` is header-only: shared data structs, constants, small `inline` helpers
- Tests: `tests/test_<module>.cpp`

**Functions:**
- `snake_case`, verb-first: `make_state`, `parse_cli`, `validate_config`, `extract_a_tile`, `write_c_tile`
- Prefixes in use: `make_` (construct and return), `check_` (return a result), `assert_` (abort in debug), `print_` (write to `std::ostream&`)
- Index conversions read `x_from_y` / `x_index`: `tile_from_index`, `tile_index` (`src/tiles.cpp`)

**Variables:**
- `snake_case` for locals, parameters, and struct fields: `ticks_left`, `bytes_in_flight`
- Private class members take a trailing underscore: `events_` (`include/sim/trace.hpp`)
- Public struct fields take no suffix
- Matrix/tile dimensions use `m`, `k`, `n`; coordinates use `m_tile`, `k_tile`, `n_tile`
- Put units in the name: `dram_bw_bytes_per_tick`, `cycles_remaining`, `stall_dram_wait`
- Test failure counter is the only `g_` global: `g_test_fails` (`tests/test_harness.hpp`)

**Types:**
- `PascalCase` for structs, classes, enums: `SimConfig`, `BufferBank`, `TraceWriter`
- Result structs end in `Result`: `ParseResult`, `CheckResult`, `InvariantResult`, `SimResult`
- Use `enum class`. Enumerator casing has two styles: `BankState::EMPTY` (UPPER_CASE, as written in `DESIGN.md`) and `TraceTrack::Dma` (PascalCase). Match the enum you extend; use PascalCase for a new enum.
- Constants: `kPascalCase` with `inline constexpr` in headers: `kTileDim`, `kTileElems`, `kBankCount` (`include/sim/types.hpp`)

## Code Style

**Formatting:**
- No formatter config (`.clang-format` not detected); match by hand
- 2-space indent, no tabs, Google-like layout
- 80-column target (a few lines in `src/matrix.cpp`, `src/config.cpp`, `tests/test_tiles.cpp` run slightly over)
- Opening brace on the same line; braces on every `if` / `for` body, including one-liners
- `&` and `*` bind to the type: `const Matrix& a`, `char* end`
- `case` labels indented one level inside `switch`
- Close namespaces with `}  // namespace sim` (two spaces before `//`)

**Linting:**
- No linter config (`.clang-tidy` not detected)
- Compiler warnings are the lint gate: `-Wall -Wextra -Wpedantic` on all three targets. Keep the build warning-free. `-Werror` is not set.
- Add the same `target_compile_options` line to any new target in `CMakeLists.txt`

**Types and casts:**
- Dimensions, tile coordinates, and tick countdowns are `int`
- Cycle and byte counters are `uint64_t`; trace timestamps are `int64_t` (written without `std::`)
- Matrix data and accumulators are `float`; CLI tolerance is `double`
- Cast explicitly with `static_cast`, especially `static_cast<size_t>(...)` when indexing containers. No C-style casts.
- Mark locals `const` when they are not reassigned
- Spell out types; `auto` appears only for the lambda in `src/config.cpp`

## Import Organization

**Order (blank line between groups, alphabetical within a group):**
1. The file's own header: `#include "sim/state.hpp"` (in tests: `#include "test_harness.hpp"`)
2. Other project headers: `#include "sim/config.hpp"`
3. Standard library: `#include <stdexcept>`

Example (`src/state.cpp`):
```cpp
#include "sim/state.hpp"

#include "sim/config.hpp"
#include "sim/matrix.hpp"
#include "sim/tiles.hpp"

#include <stdexcept>
```

**Path Aliases:**
- Include project headers as `"sim/<name>.hpp"`; `include/` is a PUBLIC include directory of `sim_lib`
- Prefer `<iosfwd>` in headers that only name stream types (`include/sim/config.hpp`, `include/sim/report.hpp`)
- No `using namespace`; qualify as `sim::` outside the namespace (`src/main.cpp`, `tests/`)

## Error Handling

Pick the mechanism by who caused the error.

**1. User input: return a value, do not throw** (`src/config.cpp`)
- `validate_config()` returns an error `std::string`; empty means valid
- `parse_cli()` returns `ParseResult { ok, help, config, error }`
```cpp
if (config.dram_latency <= 0) {
  return "dram-latency must be positive";
}
```
Add new config rules to `validate_config()` so both the CLI and `make_state()` enforce them.

**2. Library precondition violations: throw a standard exception**
- `std::invalid_argument` for bad shapes or config (`src/state.cpp`, `src/matrix.cpp`, `src/check.cpp`, `src/tiles.cpp`)
- `std::runtime_error` for I/O failure (`TraceWriter::write_file` in `src/trace.cpp`)
```cpp
if (a.rows != config.m || a.cols != config.k) {
  throw std::invalid_argument("A shape must be m x k");
}
```
No custom exception types.

**3. Simulator invariants: return `InvariantResult`** (`src/invariants.cpp`)
```cpp
if (state.dma.ticks_left < 0) {
  return fail("dma.ticks_left must be >= 0");
}
return {};  // success
```
- Add new invariants to `check_tick_invariants()` or `check_finished_invariants()` so tests can inspect them without aborting
- `assert_tick_invariants()` wraps the tick check in `assert`, compiled out under `NDEBUG`. Its `assert(result.ok && result.error.c_str())` does not print the error text; call `check_tick_invariants()` to read the message.

**4. Top level** (`src/main.cpp`)
- Catch `const std::exception&`, print `error: <what>` to `std::cerr`, return `1`
- Parse failures print the error plus help to `std::cerr`, return `1`; `--help` returns `0`

**Unchecked paths (caller's responsibility):**
- `matrix_at()` (`src/matrix.cpp`), `extract_a_tile()` / `extract_b_tile()` (`src/tiles.cpp`) do no bounds checking
- `parse_int()` (`src/config.cpp`) narrows `long` to `int` without a range check (`--m 4294967304` is accepted as `8`). Range-check before narrowing in any new numeric parser.

**Error message style:** lowercase start, no trailing period, name the offending flag or field: `"missing value for --trace"`, `"reference_matmul inner dimensions must match"`.

## Logging

**Framework:** None. Use `std::ostream`.

**Patterns:**
- Printing functions take `std::ostream& out` (`print_help`, `print_report`, `print_config_summary`); only `src/main.cpp` passes `std::cout` / `std::cerr`
- Do not print from `sim_lib` internals
- The stdout report format is a contract defined under "Stdout Contract" in `DESIGN.md`; labels are column-aligned in `src/report.cpp`. Change both together.
- Simulation timeline data goes through `TraceWriter` (`include/sim/trace.hpp`), not stdout

## Comments

**When to Comment:**
- Sparingly. State units, layout, or allowed values as trailing comments on fields:
```cpp
int target_buf_id = -1;  // 0 or 1
std::vector<float> data;  // row-major
```
- Document a function's contract above its declaration in the header (`include/sim/state.hpp`, `include/sim/config.hpp`)
- Show the expected numbers for hand-computed test data (`tests/test_check.cpp`)

**JSDoc/TSDoc:**
- Not applicable. No Doxygen blocks; plain `//` only.

## Function Design

**Size:** Short, single-purpose functions. `parse_cli()` (`src/config.cpp`) is the one long function.

**Parameters:**
- Inputs by `const T&`; scalars by value
- Outputs that reuse a buffer by non-const reference, placed last: `extract_a_tile(a, tile, out)`
- Mutated targets by non-const reference, placed first: `write_c_tile(c, tile, acc)`, `fill_deterministic(a, b)`
- No raw owning pointers, no `new` / `delete`

**Return Values:**
- Return structs by value (`SimState`, `TileShape`, `CheckResult`)
- Never return bare `bool` for a failure that needs explanation; use a result struct or error string

## Module Design

**Exports:**
- Headers start with `#pragma once` and declare only the public API
- File-local helpers go in an anonymous namespace inside `namespace sim`:
```cpp
namespace sim {
namespace {

bool valid_buf_id(int id) { return id == 0 || id == 1; }

}  // namespace
```
- Plain data is a `struct` with in-class default initializers on every scalar field; use `class` only when state is encapsulated (`TraceWriter`)
- Put shared structs in `include/sim/types.hpp`; keep module-specific result structs in that module's header

**Barrel Files:** Not used. Include the specific header you need.

## Simulator Rules (from `DESIGN.md`)

- Single-threaded and deterministic: no threads, clocks, or randomness. Use `fill_deterministic()` for data.
- The tick loop follows the "Tick Order" sequence exactly (complete DMA, prefetch, dispatch, step or stall, trace and advance)
- Each cycle lands in exactly one bucket of `Stats`
- Derive sizes and timing from the constants and helpers in `include/sim/types.hpp` (`kTileBytes`, `kMacCycles`, `dma_ticks()`); do not repeat literals. Existing message strings and `print_help()` hardcode `8` / `64`.
- All mutable run state belongs in `SimState` (`include/sim/state.hpp`); no mutable globals in `sim_lib`
- Register every new `.cpp` in `CMakeLists.txt` (sources are listed explicitly, not globbed)

---

*Convention analysis: 2026-12-23*
