# Stack Research

**Domain:** Small deterministic C++ cycle-approximate hardware simulator (NPU systolic matmul) with Chrome/Perfetto traces
**Researched:** 2026-12-23
**Confidence:** HIGH for the recommendations; MEDIUM for claims about what the wider field typically does (no web search was available, see Sources)

## Verdict for the roadmap

**Add no libraries.** The tick loop, stats, C writeback, golden check, Perfetto trace and demo need only C++17, CMake/CTest and the code already in `sim_lib`. The stack work for this milestone is three small build and test changes:

1. Add `-ffp-contract=off` to all targets.
2. Run invariant checks without depending on `assert()`.
3. Add a CTest determinism test (run twice, compare bytes), plus an opt-in ASan/UBSan build.

## Recommended Stack

### Core Technologies

| Technology | Version | Purpose | Why Recommended | Confidence |
|------------|---------|---------|-----------------|------------|
| ISO C++ | C++17, extensions OFF (keep) | Simulator, tick loop, golden check | Already in place and sufficient. C++20/23 adds nothing a tick loop over fixed 8x8 tiles needs, and moving means touching a working scaffold. | HIGH |
| CMake + CTest | 4.5.2 installed (latest tag, 2026-12-18); set minimum to 3.20 | Build and test | Already works. 3.20 matches the documented `ctest --test-dir` demo command (3.16 is declared today). | HIGH |
| AppleClang | 16.0.0 (installed) | Compiler, arm64 | Already works; ASan and UBSan verified locally. No toolchain change. | HIGH |
| Hand-written tick loop (`while (!state.done)`) | in-repo | Simulation kernel | One clock, one DMA slot, one grid. The five ordered steps in `DESIGN.md` *are* the model; a simulation framework would hide the thing being learned. | HIGH |
| Chrome Trace Event JSON via existing `TraceWriter` | format, not a library | Perfetto output | Verified: current `TraceWriter` output loads in Perfetto v60.0 `trace_processor` with `DMA`, `MAC`, `STALL` process/thread names and no import errors. | HIGH |
| Perfetto UI / `trace_processor` | v60.0 (tag 2026-12-18) | View and query `out.json` | Viewer for the demo. `trace_processor` also lets you check the trace with SQL. Neither is linked into the simulator. | HIGH |

### Supporting Libraries

Standard library only.

| Header | Purpose | When to Use | Confidence |
|--------|---------|-------------|------------|
| `<cstdint>` | `uint64_t` cycle and byte counters, `int64_t` trace `ts`/`dur` | All stats and timing. Keep floating point out of timing decisions. | HIGH |
| `<array>`, `<vector>` | Banks, tile buffers, grid accumulators | Allocate once in `make_state`, reuse per tile. | HIGH |
| `<cmath>` | `std::isfinite`, `std::fabs` | Golden check NaN/Inf fix. Also require `data.size() == rows * cols`. | HIGH |
| `<algorithm>` | `std::max` | Error bound. For order-independent comparison use `abs_tol + rel_tol * fabs(ref)`; see the note below. | HIGH |
| `<stdexcept>` | Invariant failures | Throw `std::logic_error(result.error)` from the loop so checks run in every build type. | HIGH |

**Golden tolerance note:** if the MAC step does `acc[i] += a * b` with `k_tile` ascending, the operation order matches `reference_matmul` and results should be bit-identical, so no tolerance library or compensated summation is needed. Add a tiled-vs-reference test at n = 128 or larger to prove it.

### Development Tools

| Tool | Purpose | Notes | Confidence |
|------|---------|-------|------------|
| `-ffp-contract=off` | Same float results across compilers and opt levels | Verified locally: AppleClang 16 on arm64 emits `fmadd` for `a*b+c` by default, even at `-O0`; the flag removes it. GCC docs give `fast` as the default outside standards-mode C, so C++ builds contract there too. | HIGH |
| `-fsanitize=address,undefined -fno-sanitize-recover=all` | Catch indexing and overflow bugs | The current tests pass under it. `CONCERNS.md` lists unchecked indexing and `int` overflows it would catch. Keep opt-in. | HIGH |
| CTest + `cmake -E compare_files` | Determinism test | Script below; no new dependency. | HIGH |
| Existing `tests/test_harness.hpp` (`CHECK`) | Unit tests | Keep. Add accounting identity, byte total, single/double buffer overlap, and NaN tests to `sim_tests`. | HIGH |
| `trace_processor_shell` | Optional manual trace check | From the [v60.0 release](https://github.com/google/perfetto/releases/tag/v60.0) (`mac-arm64.zip` runs on this host). Do not make `ctest` depend on it, since that would need a download. | HIGH |

## Installation

Nothing to install. No package manager, `FetchContent` or submodules.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure

# Optional sanitizer build, after adding the option below
cmake -S . -B build-asan -DSIM_SANITIZE=ON && cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

`CMakeLists.txt` additions. Tested in a scratch copy: the sanitizer build passes `sim_tests` and all three targets receive the flags. The determinism script was tested with a stand-in binary, since `sim_npu` writes no trace yet.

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

add_test(NAME determinism
  COMMAND ${CMAKE_COMMAND} -DBIN=$<TARGET_FILE:sim_npu>
          -P ${CMAKE_SOURCE_DIR}/tests/determinism.cmake)
```

`tests/determinism.cmake` (same trace path both times, so stdout must match too):

```cmake
foreach(run a b)
  execute_process(COMMAND ${BIN} --trace det.json OUTPUT_FILE det_${run}.txt RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "run ${run} failed: ${rc}")
  endif()
  file(RENAME det.json det_${run}.json)
endforeach()
foreach(ext txt json)
  execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files det_a.${ext} det_b.${ext} RESULT_VARIABLE diff)
  if(diff)
    message(FATAL_ERROR "non-deterministic ${ext} output")
  endif()
endforeach()
```

## Trace emission rules (verified against Perfetto v60.0)

| Rule | Evidence | Confidence |
|------|----------|------------|
| Keep `ts` = integer cycle and state "1 µs on screen = 1 cycle" in the demo doc | `ts: 28` imported as 28000 ns; the importer multiplies by 1000 | HIGH |
| Do not rely on `"displayTimeUnit":"ns"` to rescale | Importer only counts it (`json_display_time_unit` stat). Keep the key, since `DESIGN.md` requires it | HIGH |
| Emit one `"X"` event per contiguous interval, not one per tick | Keeps the file small and the lanes readable; `add_complete` already supports it | HIGH |
| Never partially overlap two slices on one lane | A probe raised `slice_spill_overlapping_complete_event` (severity `error`) and moved the slice to an overflow track. Back-to-back slices are fine | HIGH |
| Counters (`"ph":"C"` with numeric `args`) are optional | They import correctly, but `TraceWriter` has no `add_counter`. Add one only if the demo needs a bytes or bank-state graph | HIGH |

## Alternatives Considered

| Recommended | Alternative | When to Use Alternative | Confidence |
|-------------|-------------|-------------------------|------------|
| Hand-written tick loop | [SystemC](https://github.com/accellera-official/systemc) 3.0.3 (2026-11-17) | Modelling many concurrent modules, TLM interfaces, or co-simulating with RTL | MEDIUM |
| Hand-written tick loop | [gem5](https://github.com/gem5/gem5) 26.0 (2026-10-21) or [SST](https://github.com/sstsimulator/sst-core) | Full-system or memory-hierarchy research with CPU, caches, interconnect | MEDIUM |
| Own C++ model | [SCALE-Sim](https://github.com/scalesim-project/SCALE-Sim) 3.1.0 (2026-12-22) | Sweeping systolic array design points rather than learning to build one. Useful as outside reading; its numbers will not match this 8-cycle tile abstraction | MEDIUM |
| Hand-written JSON writer | [nlohmann/json](https://github.com/nlohmann/json) 3.12.0 | If the program ever has to *parse* JSON (config or trace input) | HIGH |
| Chrome JSON | Perfetto SDK / TrackEvent protobuf (v60.0) | Very large traces, or tracing a real application at runtime | MEDIUM |
| `CHECK` harness | [GoogleTest](https://github.com/google/googletest) 1.18.0 (C++17+), [Catch2](https://github.com/catchorg/Catch2) 3.16.1, [doctest](https://github.com/doctest/doctest) 2.5.3 | A larger suite that needs fixtures, filtering or parameterized cases. doctest is the lightest | HIGH |
| `parse_cli` | [CLI11](https://github.com/CLIUtils/CLI11) 2.7.2 | Subcommands or config files | HIGH |
| Unix Makefiles | [Ninja](https://github.com/ninja-build/ninja) 1.13.2 | Only if build time matters; it is not installed here | HIGH |

## What NOT to Use

| Avoid | Why | Use Instead | Confidence |
|-------|-----|-------------|------------|
| SystemC, gem5, SST | Large dependency and their own scheduling semantics for a one-clock model | The five-step loop | HIGH |
| Perfetto SDK (`perfetto.h`) | It instruments running software; simulated-cycle tracks need explicit custom timestamps plus a tracing session, and protobuf output replaces the required `out.json` | `TraceWriter` | MEDIUM |
| JSON, CLI, test or formatting libraries | Breaks the standard-library-only constraint and replaces code that exists and is tested | Existing code | HIGH |
| `std::thread`, `std::async`, parallel algorithms | Breaks deterministic ordering | Single-threaded loop | HIGH |
| `std::chrono` or any wall-clock value in stats or trace; `std::random_device` | Output changes between runs | `uint64_t` cycle counter, `fill_deterministic` | HIGH |
| `std::unordered_map` iteration to order trace events or output | Order is unspecified | `std::vector` in emission order | HIGH |
| `-ffast-math` / `-Ofast` | Permits reassociation and lets the compiler assume no NaN/Inf, which can disable the `isfinite` fix | Default FP model + `-ffp-contract=off` | HIGH |
| `assert()` as the only invariant enforcement | Compiled out under `NDEBUG`; `PROJECT.md` requires invariants on every run. The current form also does not reliably show the error text | `check_tick_invariants` then throw with `result.error` | HIGH |
| `"B"`/`"E"` pairs in the tick loop | An unmatched or misordered pair corrupts a lane | `"X"` via `add_complete`, emitted when the interval closes | HIGH |
| BLAS, Eigen or SIMD kernels for golden or MAC | Different summation order, plus a dependency | Scalar loops in ascending `k` | HIGH |

## Stack Patterns by Variant

**If traces reach millions of events (large `m`/`k`/`n`):**
- Coalesce spans first, then stream to `std::ofstream` instead of building one string.
- `to_json()` holds the whole document in memory today. The default 64x64x64 does not need this.

**If Linux/GCC is added:**
- The same flags apply (`-ffp-contract=off` matters more there). MSVC is out of scope.

## Version Compatibility

| Component | Compatible With | Notes |
|-----------|-----------------|-------|
| CMake 4.5.2 | `cmake_minimum_required` 3.16 or 3.20 | Either is accepted |
| `ctest --test-dir` | CTest 3.20+ | Reason to raise the declared minimum |
| `target_link_options` | CMake 3.13+ | Used by the sanitizer option |
| Existing `TraceWriter` JSON | Perfetto v60.0 | Verified by import and SQL query |

## Sources

Web search and web fetch were unavailable to this research agent, and Context7 was not used (the recommended stack has no third-party library). Verification used upstream repositories and local experiments.

- [Perfetto "other formats" doc](https://perfetto.dev/docs/getting-started/other-formats), read from `google/perfetto` `main`: Chrome JSON support, microsecond `ts`, nesting requirement (HIGH)
- [Perfetto JSON tokenizer source](https://github.com/google/perfetto/blob/main/src/trace_processor/importers/json/json_trace_tokenizer.cc): `ts`/`dur` scaling, `displayTimeUnit` handling (HIGH)
- Perfetto v60.0 `trace_processor_shell` run locally on `TraceWriter` output, with overlap and counter probes (HIGH)
- [Clang User's Manual, `-ffp-contract`](https://clang.llvm.org/docs/UsersManual.html) (LLVM 23.1.8 source) and [GCC optimize options](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html) (`master` source), plus a local assembly check (HIGH)
- Upstream git tags for all versions above; dates are tag commit dates (HIGH). A tag is not proof of a published release page
- [GoogleTest v1.18.0 README](https://github.com/google/googletest/blob/v1.18.0/README.md): C++17 minimum (HIGH)
- Positioning of SystemC, gem5, SST, SCALE-Sim and the Perfetto SDK: background knowledge, not re-checked (MEDIUM)

---
*Stack research for: deterministic C++ cycle-approximate NPU simulator*
*Researched: 2026-12-23*
