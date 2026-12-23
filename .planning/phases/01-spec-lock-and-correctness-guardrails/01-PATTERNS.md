# Phase 1: Spec Lock and Correctness Guardrails - Pattern Map

**Mapped:** 2026-12-23
**Files analyzed:** 10 (all modifications; no new source files required)
**Analogs found:** 10 / 10 files (4 sub-patterns have no analog, see "No Analog Found")

## File Classification

| Modified File | Role | Data Flow | Closest Analog | Match Quality | Needed |
|---------------|------|-----------|----------------|---------------|--------|
| `DESIGN.md` | spec (docs) | event-driven (tick state machine) | itself (Tick Order, Invariants) | in-place | yes |
| `src/check.cpp` | utility (referee) | transform | itself; guard style in `src/tiles.cpp` | in-place | yes |
| `include/sim/check.hpp` | utility (header) | transform | `include/sim/config.hpp` (contract comment) | role-match | yes (comment), signature only if a `rel_tol` flag |
| `tests/test_check.cpp` | test | transform | itself; block style in `tests/test_config.cpp` | in-place | yes |
| `src/config.cpp` | config | request-response (CLI) | itself | in-place | yes |
| `include/sim/config.hpp` | config (header) | request-response | itself | in-place | only if caps are exposed here |
| `tests/test_config.cpp` | test | request-response | itself | in-place | yes |
| `CMakeLists.txt` | config (build) | batch | itself | in-place | discretionary |
| `include/sim/types.hpp` | model (constants) | - | itself (constants block) | in-place | only for caps / `kRelTol` / `rel_tol` field |
| `README.md` | docs | - | itself | in-place | only if CMake minimum, flags or limits change |

Not in scope: `src/main.cpp` (already exits 1 on a parse error), `src/invariants.cpp`, any tick-loop source.

## Pattern Assignments

### `DESIGN.md` (spec, event-driven)

**Current section to replace** (`# Tick Order`, lines 87-98). D-04: replace the text, do not add an overriding table beside the old steps.

Lines 89-94:
```text
Run this exact sequence on every iteration of while (!done) so bank transitions never race and cycle buckets stay mutually exclusive:

Complete DMA: If dma.busy, decrement dma.ticks_left. When it reaches 0, set banks[dma.target_buf_id].state = BankState::READY, add dma.bytes_in_flight to stats.bytes_from_dram, and clear dma.busy = false.
Prefetch next tile: If !dma.busy and there is a remaining tile to schedule, pick an EMPTY bank (if !config.double_buffer, only start when grid.busy == false). Set bank.state = BankState::LOADING, populate dma, and compute ticks_left = config.dram_latency + ceil(bytes / config.dram_bw_bytes_per_tick).
Dispatch grid: If !grid.busy, find a READY bank matching the next needed k_tile (or start of a new (m_tile, n_tile) output tile). Mark bank.state = BankState::COMPUTING, set grid.busy = true, and set grid.cycles_remaining (e.g., 8 for cycle-approximate tile execution).
Step grid or record stall:
```

**Style to keep:** `# Heading` sections, one plain-text paragraph per step starting with a label and colon, code identifiers written as in the headers (`dma.ticks_left`, `BankState::READY`). The five step names (Complete DMA, Prefetch, Dispatch, Step grid or record stall, Emit trace & advance) match SIM-01. The semantics table comes from `.planning/research/SUMMARY.md` ("Semantics to lock in DESIGN.md").

**Identifiers the new rules should use** (they exist in code, and `DESIGN.md` is missing or silent on them):

| Identifier | Where | Note |
|------------|-------|------|
| `grid.draining`, `grid.drain_remaining` | `include/sim/types.hpp` lines 43-52 | Absent from the `DESIGN.md` `SystolicGrid` struct (line 69 on) |
| `schedule.next_prefetch`, `schedule.next_compute` | `ScheduleCursor`, `types.hpp` | D-01 dispatch rule depends on `next_compute` |
| `completed_dma_transfers` | `SimState` | `src/invariants.cpp` lines 27-30 require `bytes_from_dram == completed_dma_transfers * kTileBytes`, so step 1 must increment it |
| `kMacCycles`, `kDrainCycles`, `dma_ticks()` | `types.hpp` lines 101-112 | Name these, avoid new literals |

The rules must stay consistent with the existing active-grid check (`src/invariants.cpp` lines 61-69):
```cpp
  const bool grid_active = state.grid.busy || state.grid.draining;
  if (grid_active) {
    if (!valid_buf_id(state.grid.active_buf_id)) {
      return fail("grid.active_buf_id must be 0 or 1 while active");
    }
    if (state.banks[static_cast<size_t>(state.grid.active_buf_id)].state !=
        BankState::COMPUTING) {
      return fail("active grid bank must be COMPUTING");
    }
  }
```

**Other lines to reconcile** (success criterion 4: exactly one rule per topic):
- Line 103: `within config.abs_tol` is the golden tolerance rule. Update it here (including any `rel_tol`), and state it once.
- Line 105: "once termination accounting is finalized" must go; termination is now defined.
- Lines 132-134: trace section refers to "step 1-2" and "step 4"; keep the numbering consistent and decide where drain appears (research: MAC lane).
- Lines 34-85: the struct listing needs the drain fields, and `rel_tol` if it becomes a flag.

The golden tolerance rule must be written in Phase 1 even though CHK-03 (the `n >= 128` proof) is mapped to Phase 2.

---

### `src/check.cpp` (utility, transform)

**Analog:** itself.

**Imports** (lines 1-6): own header, project headers, then standard headers.
```cpp
#include "sim/check.hpp"

#include "sim/matrix.hpp"

#include <cmath>
#include <stdexcept>
```

**Core pattern to harden** (lines 10-27):
```cpp
CheckResult check_against_reference(const Matrix& c, const Matrix& a,
                                    const Matrix& b, double abs_tol) {
  const Matrix golden = reference_matmul(a, b);
  if (c.rows != golden.rows || c.cols != golden.cols) {
    throw std::invalid_argument("C shape must match A x B");
  }

  CheckResult result;
  result.max_abs_err = 0.0f;
  for (size_t i = 0; i < c.data.size(); ++i) {
    const float err = std::fabs(c.data[i] - golden.data[i]);
    if (err > result.max_abs_err) {
      result.max_abs_err = err;
    }
  }
  result.pass = static_cast<double>(result.max_abs_err) <= abs_tol;
  return result;
}
```

**Defects in this excerpt:**
- `err > max` is false for NaN, so an all-NaN `C` passes.
- The loop bound is `c.data.size()`: empty data passes, and longer data reads past `golden.data`.

**Guard pattern for size checks** (`src/tiles.cpp` lines 8-16), if a file-local helper is wanted:
```cpp
namespace {

void require_tile_vector(const std::vector<float>& tile, const char* name) {
  if (static_cast<int>(tile.size()) != kTileElems) {
    throw std::invalid_argument(std::string(name) + " must have 64 elements");
  }
}

}  // namespace
```

**Error convention:** bad shape throws `std::invalid_argument`; a numeric mismatch returns `pass = false`. Follow it: size mismatch belongs with the existing shape `throw`, NaN/Inf with the result. CHK-02 says "FAIL", and the roadmap says "does not PASS"; a throw satisfies the latter, so the plan should state which behavior the tests assert.

**Traps for the plan:**
- Check `std::isfinite` on **both** `c.data[i]` and `golden.data[i]` before any tolerance comparison. With a relative term, an infinite golden value makes the bound infinite, and `inf <= inf` passes.
- Set `max_abs_err` to infinity (not NaN) for a non-finite element. Infinity survives the later `err > max` comparisons.
- Reject empty explicitly. `make_matrix` allows 0 dimensions, so an empty `C` against an empty golden satisfies every size equality and currently passes.
- A relative term is per element (`err <= abs_tol + rel_tol * |golden|`), so `pass` can no longer be derived from `max_abs_err` after the loop.

---

### `include/sim/check.hpp` (header)

Current declaration (lines 1-10) has no contract comment. **Analog** (`include/sim/config.hpp` lines 17-18):
```cpp
// Empty string means the config is valid.
std::string validate_config(const SimConfig& config);
```
Add the same kind of `//` comment above `check_against_reference` stating what throws and what returns `pass = false`. No Doxygen.

---

### `src/config.cpp` (config, request-response)

**Analog:** itself.

**Imports** (lines 1-5):
```cpp
#include "sim/config.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
```

**Parser with the truncation defect** (lines 10-21, anonymous namespace):
```cpp
bool parse_int(const std::string& text, int& out) {
  if (text.empty()) {
    return false;
  }
  char* end = nullptr;
  const long value = std::strtol(text.c_str(), &end, 10);
  if (end == text.c_str() || *end != '\0') {
    return false;
  }
  out = static_cast<int>(value);
  return true;
}
```
Range-check before the `static_cast` (and check `errno == ERANGE`). `long` is 64-bit on this host, so `--m 4294967304` becomes `8`. Caps in `validate_config` alone cannot catch this because truncation happens first.

**Validation pattern** (lines 40-61): one `if` per rule, return a message naming the flag, `{}` when valid. Add caps and finiteness here so `make_state` gets them too.
```cpp
std::string validate_config(const SimConfig& config) {
  if (config.m <= 0 || config.k <= 0 || config.n <= 0) {
    return "m, k, and n must be positive";
  }
  if (config.m % kTileDim != 0 || config.k % kTileDim != 0 ||
      config.n % kTileDim != 0) {
    return "m, k, and n must be multiples of 8";
  }
  ...
  if (config.abs_tol < 0.0) {
    return "abs-tol must be non-negative";
  }
```
`abs_tol < 0.0` is false for NaN and `+inf`; add `!std::isfinite(config.abs_tol)` (needs `<cmath>`).

**Parse error pattern** (lines 111-115), reused by an out-of-range integer:
```cpp
      int value = 0;
      if (!parse_int(raw, value)) {
        result.error = "invalid integer for " + flag;
        return result;
      }
```

**Float flag pattern** (lines 130-140), copy for `--rel-tol` if a flag is chosen:
```cpp
    if (flag == "--abs-tol") {
      const char* raw = take_value("--abs-tol");
      if (raw == nullptr) {
        return result;
      }
      if (!parse_double(raw, result.config.abs_tol)) {
        result.error = "invalid float for --abs-tol";
        return result;
      }
      continue;
    }
```

**Help text** (`print_help`, lines 63-75): update when limits or flags change.
```cpp
      << "  --abs-tol <float>      golden check absolute tolerance (default 1e-3)\n"
```

**Overflow sites that bound the caps** (the values are planner discretion; these are hard ceilings):

| Expression | Location | Ceiling |
|------------|----------|---------|
| `(kTileBytes + bw - 1) / bw` | `types.hpp` lines 105-108 | `bw <= INT_MAX - 511` |
| `dram_latency + dma_transfer_ticks` | `types.hpp` lines 110-112 | `latency <= INT_MAX - 512` |
| `m_tiles * n_tiles * k_tiles` | `src/tiles.cpp` `tile_count` | each of `m`, `k`, `n` `<= 10320` |

Caps must still admit the planned test sizes (`n` up to 512, `--dram-bw 512`).

---

### `include/sim/config.hpp` (header)

`ParseResult` (lines 10-15) already carries `ok` and `error`; no new result type is needed. Change it only if cap constants are declared here.

---

### `include/sim/types.hpp` (constants)

**Constant pattern** (lines 97-103):
```cpp
inline constexpr int kTileDim = SystolicGrid::kDim;
inline constexpr int kTileElems = kTileDim * kTileDim;
inline constexpr int kTileBytes =
    2 * kTileDim * kTileDim * static_cast<int>(sizeof(float));
inline constexpr int kMacCycles = kTileDim;
inline constexpr int kDrainCycles = kTileDim;
inline constexpr int kBankCount = 2;
```
Use this form (`inline constexpr`, `kPascalCase`) for `kMaxDim`, `kMaxDramLatency`, `kMaxDramBw` or `kRelTol`.

If `rel_tol` is a flag instead, add it next to `abs_tol` in `SimConfig` (line 24, `double abs_tol = 1e-3;`), then thread it through `parse_cli`, `validate_config`, `print_help`, the check signature, the `DESIGN.md` struct and the README flag table. A constant touches far fewer places.

---

### `tests/test_check.cpp` (test)

**Imports** (lines 1-4): add `<limits>` for NaN/Inf.
```cpp
#include "test_harness.hpp"

#include "sim/check.hpp"
#include "sim/matrix.hpp"
```

**Negative-case pattern** (lines 33-41): copy a good `C`, corrupt it, assert the result. The fixture `a`, `b`, `c` (2x3 by 3x2, hand-computed) is already set up in `test_check()`.
```cpp
  const sim::CheckResult pass = sim::check_against_reference(c, a, b, 1e-6);
  CHECK(pass.pass);
  CHECK(pass.max_abs_err == 0.0f);

  sim::Matrix bad = c;
  sim::matrix_at(bad, 0, 0) = 0.0f;
  const sim::CheckResult fail = sim::check_against_reference(bad, a, b, 1e-3);
  CHECK(!fail.pass);
  CHECK(fail.max_abs_err > 1.0f);
```

**Cases to cover:** one NaN element, all NaN, `+inf` and `-inf`, `data` cleared, `data` too short, `data` too long, wrong `rows`/`cols`, default-constructed `Matrix{}`.

---

### `tests/test_config.cpp` (test)

**CLI helper** (lines 10-19), reuse as is:
```cpp
sim::ParseResult parse(const std::vector<std::string>& args) {
  std::vector<char*> argv;
  std::string exe = "sim_npu";
  argv.push_back(exe.data());
  std::vector<std::string> storage = args;
  for (std::string& arg : storage) {
    argv.push_back(arg.data());
  }
  return sim::parse_cli(static_cast<int>(argv.size()), argv.data());
}
```

**Rejection case pattern** (lines 52-56): one braced block per case, assert `!ok` and an error substring.
```cpp
  {
    const sim::ParseResult parsed = parse({"--m", "60"});
    CHECK(!parsed.ok);
    CHECK(parsed.error.find("multiples of 8") != std::string::npos);
  }
```
Keep the existing message substring `multiples of 8`. For `4294967304`, assert on `invalid integer` so the test proves rejection at parse time.

**Cases to cover:** `4294967304`, `2147483648`, `99999999999999999999`, `--dram-bw 2147483647`, `--dram-latency 2147483647`, over-cap and at-cap dimensions, `--abs-tol` of `-1`, `nan`, `inf`, `1e999`, and one accepted-values case (the all-flags block at lines 36-50 already covers success criterion 3).

The all-flags block shows the accept pattern. `validate_config` can also be tested directly on a `sim::SimConfig`, with no argv.

---

### `CMakeLists.txt` (build)

**Current pattern** (lines 1-6, 17-19, 34-37):
```cmake
cmake_minimum_required(VERSION 3.16)
project(sim_npu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
...
)
target_include_directories(sim_lib PUBLIC include)
target_compile_options(sim_lib PRIVATE -Wall -Wextra -Wpedantic)
...
target_link_libraries(sim_tests PRIVATE sim_lib)
target_include_directories(sim_tests PRIVATE tests)
target_compile_options(sim_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sim_tests COMMAND sim_tests)
```
`-ffp-contract=off` must reach all three targets (lines 19, 23, 36), including `sim_lib`, which holds `reference_matmul`. Sources are listed explicitly. No new `.cpp` is expected in this phase.

---

### `README.md` (docs)

The Requirements section says "CMake 3.16 or newer"; the flag table (`--m` through `--help`) has no limits column. Update both if Phase 1 changes them.

## Shared Patterns

### Errors as values for user input, exceptions for preconditions
**Source:** `src/state.cpp` lines 11-15
**Apply to:** `config.cpp`, `check.cpp`
```cpp
SimState make_state(const SimConfig& config, const Matrix& a, const Matrix& b) {
  const std::string error = validate_config(config);
  if (!error.empty()) {
    throw std::invalid_argument(error);
  }
```

### Exit code on rejected input (already in place)
**Source:** `src/main.cpp` lines 16-20
**Apply to:** success criterion 2; no change needed
```cpp
  if (!parsed.ok) {
    std::cerr << "error: " << parsed.error << "\n";
    sim::print_help(std::cerr);
    return 1;
  }
```

### Test harness
**Source:** `tests/test_harness.hpp` lines 8-15
**Apply to:** `test_check.cpp`, `test_config.cpp`

`CHECK(cond)` increments `g_test_fails` and continues. Add cases inside the existing `test_check()` and `test_config()`. A new test file would also need edits to `test_harness.hpp`, `test_main.cpp` and `CMakeLists.txt`.

### Code style
2-space indent, 80 columns, braces on every body, `static_cast` only, `const` locals, spelled-out types, `}  // namespace sim`. Keep the build warning-free under `-Wall -Wextra -Wpedantic`.

## No Analog Found

Nothing in the codebase does these (searched for `isfinite`, `isnan`, `errno`, `ERANGE`, `numeric_limits`, `<climits>`, `<limits>`, and `try`/`throw` under `tests/`).

| Sub-pattern | File | Suggested shape |
|-------------|------|-----------------|
| Integer range check | `src/config.cpp` | `errno = 0;` before `strtol`; after the `end` check, reject `errno == ERANGE`, `value < std::numeric_limits<int>::min()`, `value > std::numeric_limits<int>::max()`. Includes `<cerrno>`, `<limits>`. |
| Finiteness check | `src/check.cpp`, `src/config.cpp` | `std::isfinite` from `<cmath>`. |
| Test that expects a throw | `tests/test_check.cpp`, `test_config.cpp` | Local `bool threw = false;`, `try { ... } catch (const std::invalid_argument&) { threw = true; }`, then `CHECK(threw);`. Include `<stdexcept>`. |
| INTERFACE flags target and sanitizer option | `CMakeLists.txt` | From `.planning/research/STACK.md` (tested there in a scratch copy), below. |

```cmake
add_library(sim_flags INTERFACE)
target_compile_options(sim_flags INTERFACE -Wall -Wextra -Wpedantic -ffp-contract=off)

option(SIM_SANITIZE "Build with ASan and UBSan" OFF)
if(SIM_SANITIZE)
  target_compile_options(sim_flags INTERFACE
    -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  target_link_options(sim_flags INTERFACE -fsanitize=address,undefined)
endif()

target_link_libraries(sim_lib PUBLIC sim_flags)   # executables inherit it
```
Adopting this replaces the three per-target `target_compile_options` lines, which changes the convention in `CLAUDE.md`. Appending `-ffp-contract=off` to the three existing lines is the smaller alternative.

## Repository Hazard

`build/` is **tracked in git** (82 files, including `sim_npu`, `sim_tests`, `libsim_lib.a`, `CMakeCache.txt`), added in commit `8eed4d2`. Any rebuild or `ctest` run will show these as modified. Plans should stage files by name and never use `git add -A` or `git commit -a`. A sanitizer directory such as `build-asan/` would show as untracked, since there is no `.gitignore`. `README.md` is currently untracked.

## Metadata

**Analog search scope:** `src/`, `include/sim/`, `tests/`, `CMakeLists.txt`, `DESIGN.md`, `.planning/research/`, `.planning/codebase/CONCERNS.md`
**Method:** static reading only; nothing was built or run. Defect reproductions cited here are recorded in `CONCERNS.md`.
**Pattern extraction date:** 2026-12-23
