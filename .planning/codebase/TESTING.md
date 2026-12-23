# Testing Patterns

**Analysis Date:** 2026-12-23

## Test Framework

**Runner:**
- Custom harness in `tests/test_harness.hpp`; no third-party framework
- Registered with CTest as a single test, `sim_tests`
- Config: `CMakeLists.txt`

**Assertion Library:**
- One macro, `CHECK(cond)`. It records the failure, prints `file:line CHECK failed: expr`, and continues.

**Run Commands:**
```bash
cmake -S . -B build && cmake --build build     # Configure and build
ctest --test-dir build --output-on-failure     # Run all tests
./build/sim_tests                              # Run the binary directly
```
No watch mode and no per-test filter.

**Coverage (Apple clang):**
```bash
cmake -S . -B build-cov -DCMAKE_CXX_FLAGS="--coverage" -DCMAKE_EXE_LINKER_FLAGS="--coverage"
cmake --build build-cov && ./build-cov/sim_tests
cd build-cov && for f in CMakeFiles/sim_lib.dir/src/*.gcda; do
  xcrun llvm-cov gcov -b -o "$(dirname "$f")" "$f"
done
```

## Test File Organization

**Location:**
- Separate `tests/` directory

**Naming:**
- `tests/test_<module>.cpp`, each exposing one `void test_<module>()`

**Structure:**
```
tests/
├── test_harness.hpp       # CHECK macro, g_test_fails, test_*() declarations
├── test_main.cpp          # Calls each test_*(), returns 1 on any failure
├── test_check.cpp         # reference_matmul, check_against_reference
├── test_config.cpp        # parse_cli
├── test_invariants.cpp    # check_tick_invariants
├── test_tiles.cpp         # tiling, make_state, kTileBytes, dma_ticks
└── test_trace.cpp         # TraceWriter::to_json
```

**Adding a test module (all four steps; registration is manual):**
1. Create `tests/test_<module>.cpp` defining `void test_<module>()`
2. Declare it in `tests/test_harness.hpp`
3. Call it from `main()` in `tests/test_main.cpp`
4. Add the file to `add_executable(sim_tests ...)` in `CMakeLists.txt`

A missed step 3 builds cleanly and silently runs nothing.

## Test Structure

**Suite Organization** (`tests/test_config.cpp`): one function per module, with each case in its own brace scope:
```cpp
void test_config() {
  {
    const sim::ParseResult parsed = parse({});
    CHECK(parsed.ok);
    CHECK(parsed.config.m == 64);
  }

  {
    const sim::ParseResult parsed = parse({"--m", "60"});
    CHECK(!parsed.ok);
    CHECK(parsed.error.find("multiples of 8") != std::string::npos);
  }
}
```

**Patterns:**
- Setup: build inputs inline, or with a helper in an anonymous namespace
- Teardown: none; rely on RAII and fresh local objects per case
- Assertion: `CHECK(actual == expected)`. Exact float equality is used only for exactly representable values (`tests/test_check.cpp`, `tests/test_tiles.cpp`); compare computed simulator output with `check_against_reference()` and `config.abs_tol`.
- `CHECK` is non-fatal. Guard anything that would crash after a failed check:
```cpp
CHECK(a_tile.size() == 64);
if (a_tile.size() == 64) {
  CHECK(a_tile[63] == expected);
}
```
- An uncaught exception terminates the whole binary, skipping all later modules

## Mocking

**Framework:** None

**Patterns:** Tests use real objects. To reach a specific or illegal state, build a valid `SimState` and mutate its fields (`tests/test_invariants.cpp`):
```cpp
sim::SimState state = fresh_state();
state.dma.busy = true;
state.dma.target_buf_id = 0;
state.dma.ticks_left = 4;
state.banks[0].state = sim::BankState::COMPUTING;
state.grid.busy = true;
state.grid.active_buf_id = 0;
const sim::InvariantResult result = sim::check_tick_invariants(state);
CHECK(!result.ok);
```

**What to Mock:**
- Nothing. DRAM is already a model (`Dram` plus `dma_ticks()` in `include/sim/types.hpp`); control timing through `SimConfig::dram_latency` and `dram_bw_bytes_per_tick`.
- Capture printed output by passing a `std::ostringstream` to functions that take `std::ostream&`

**What NOT to Mock:**
- `reference_matmul()` (the golden model), `SimState`, `TraceWriter`
- Test `TraceWriter` through `to_json()` or `events()`; no filesystem access is needed

## Fixtures and Factories

**Test Data** (`tests/test_invariants.cpp`):
```cpp
sim::SimState fresh_state() {
  sim::SimConfig config;
  config.m = 16;
  config.k = 16;
  config.n = 16;
  sim::Matrix a = sim::make_matrix(config.m, config.k);
  sim::Matrix b = sim::make_matrix(config.k, config.n);
  sim::fill_deterministic(a, b);
  return sim::make_state(config, a, b);
}
```

**CLI argument helper** (`tests/test_config.cpp`): `parse({...})` builds a mutable `argv` and calls `sim::parse_cli`.

**Location:**
- Helpers are local to each test file; no shared fixture directory or data files
- Use `fill_deterministic()` (`src/matrix.cpp`) for matrices. Use 16x16x16 for multi-tile cases (8 tiles). No random data.

## Coverage

**Requirements:** None enforced

**Measured line coverage of `sim_lib` under `sim_tests`:**

| File | Lines run | Main unexercised paths |
|------|-----------|------------------------|
| `src/tiles.cpp` | 54/55 | wrong-size `acc` throw |
| `src/matrix.cpp` | 49/51 | both throws |
| `src/check.cpp` | 13/14 | shape mismatch throw |
| `src/trace.cpp` | 91/104 | `write_file`, JSON escaping |
| `src/state.cpp` | 17/20 | all three throws |
| `src/config.cpp` | 72/109 | `print_help`, `--help`, `--double-buffer`, most parse and validation errors |
| `src/invariants.cpp` | 33/69 | `check_finished_invariants`, `assert_tick_invariants`, most failure branches |
| `src/report.cpp` | 0 | whole file |

`src/main.cpp` is not exercised by any test.

## Test Types

**Unit Tests:**
- All current tests: parsing, tiling, golden matmul, trace JSON substrings, invariant checks

**Integration Tests:**
- None. The tick loop is not implemented (`src/main.cpp` prints `Tick loop:      not implemented yet`).

**E2E Tests:**
- Not used. No test invokes the `sim_npu` binary.

**Required by `DESIGN.md` ("Invariants") when the tick loop is written:**
- Final C matches `reference_matmul(A, B)` within `abs_tol`
- No bank is LOADING and COMPUTING at once, checked every tick
- `total_cycles == active_mac_cycles + drain_cycles + stall_dram_wait + stall_sram_full`
- Two identical runs give identical `Stats` and byte-identical trace JSON
- `bytes_from_dram` equals bytes of completed transfers; `acc` resets between output tiles

Cover these with double buffering both on and off.

## Common Patterns

**Async Testing:**
Not applicable (single-threaded, synchronous).

**Error Testing:**

For result-returning APIs, assert the failure and the message:
```cpp
const sim::ParseResult parsed = parse({"--m", "60"});
CHECK(!parsed.ok);
CHECK(parsed.error.find("multiples of 8") != std::string::npos);
```

Always check the message for invariant tests. A bare `CHECK(!result.ok)` passes when a different rule fires: both bank-conflict cases in `tests/test_invariants.cpp` fail on `"bank cannot be LOADING and COMPUTING"`. The `"dma.target_buf_id must differ from grid.active_buf_id"` branch in `src/invariants.cpp` cannot be reached, because the earlier LOADING/COMPUTING checks reject any such state first.

For throwing APIs, no existing test covers exceptions. Use this form with the current harness:
```cpp
bool threw = false;
try {
  sim::make_matrix(-1, 8);
} catch (const std::invalid_argument&) {
  threw = true;
}
CHECK(threw);
```

**Build type:** the default configure sets no `CMAKE_BUILD_TYPE`, so `assert` is active. A `Release` build disables `assert_tick_invariants()`; tests must call `check_tick_invariants()` directly.

---

*Testing analysis: 2026-12-23*
