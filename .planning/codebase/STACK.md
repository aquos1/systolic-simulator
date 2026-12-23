# Technology Stack

**Analysis Date:** 2026-12-23

## Languages

**Primary:**
- C++17 (ISO, compiler extensions OFF) - All simulator code in `src/`, public headers in `include/sim/`, tests in `tests/`

**Secondary:**
- CMake script - Build definition in `CMakeLists.txt`
- Markdown - Design specification in `DESIGN.md`

## Runtime

**Environment:**
- Native single-process CLI binary (`sim_npu`), single-threaded
- Links only `libc++` and `libSystem` on macOS
- Local host: macOS (Darwin 23.5.0), arm64

**Package Manager:**
- None. No Conan, vcpkg, `FetchContent`, or git submodules
- Lockfile: Not applicable

## Frameworks

**Core:**
- C++ standard library only - No application framework

**Testing:**
- Custom in-repo harness (`tests/test_harness.hpp`) - `CHECK(cond)` macro and global failure counter `g_test_fails`; no GoogleTest or Catch2
- CTest (ships with CMake) - Runs the single registered test `sim_tests`

**Build/Dev:**
- CMake, minimum 3.16 (`CMakeLists.txt`); 4.5.2 installed at `/opt/homebrew/bin/cmake`
- Unix Makefiles generator, GNU Make 3.81
- AppleClang 16.0.0 (`/usr/bin/c++`)
- Formatter/linter: Not detected (no `.clang-format` or `.clang-tidy`)

## Key Dependencies

**Critical:**
- None third-party. The C++ standard library headers in use are:
  - `<vector>`, `<array>`, `<string>`, `<cstdint>` - Core data structures (`include/sim/types.hpp`, `include/sim/state.hpp`)
  - `<iostream>`, `<iomanip>`, `<fstream>`, `<sstream>` - CLI output and trace file writing (`src/report.cpp`, `src/trace.cpp`)
  - `<cstdlib>` - `strtol` / `strtod` argument parsing (`src/config.cpp`)
  - `<cmath>` - Golden check error (`src/check.cpp`)
  - `<stdexcept>`, `<cassert>` - Error handling and invariants

**Infrastructure:**
- Hand-written JSON serializer (`src/trace.cpp`) - Use `TraceWriter` for trace output; do not add a JSON library
- Hand-written CLI parser (`src/config.cpp`) - Add new flags to `parse_cli`, `print_help`, and `validate_config`

**Dependency rule:** Keep the project standard-library only. New code must build with no network access or package install.

## Configuration

**Environment:**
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

**Build:**
- `CMakeLists.txt` - Three targets:
  - `sim_lib` (static library): every file in `src/` except `src/main.cpp`
  - `sim_npu` (executable): `src/main.cpp` + `sim_lib`
  - `sim_tests` (executable): `tests/*.cpp` + `sim_lib`
- Source files are listed explicitly. Add each new `.cpp` to `add_library(sim_lib ...)` or `add_executable(sim_tests ...)`
- Warnings on all targets: `-Wall -Wextra -Wpedantic` (not `-Werror`). Apply the same to any new target
- `CMAKE_BUILD_TYPE` is empty in `build/CMakeCache.txt`, so `NDEBUG` is undefined and `assert_tick_invariants` (`src/invariants.cpp`) is active. A `Release` build compiles it out

**Commands:**
```bash
cmake -S . -B build                          # Configure
cmake --build build                          # Build all targets
ctest --test-dir build --output-on-failure   # Run tests (needs CTest 3.20+)
./build/sim_npu --help                       # Run simulator CLI
```

## Platform Requirements

**Development:**
- C++17 compiler and CMake 3.16+
- Compile options are GCC/Clang style; MSVC is not configured
- `build/` is the out-of-source build directory. No `.gitignore` exists, so exclude `build/` when staging files

**Production:**
- Not applicable. Local educational simulator run from the command line; no install rules or packaging in `CMakeLists.txt`

## Implementation Status

- `src/main.cpp` parses the CLI, builds matrices and `SimState`, checks invariants once, and prints `Tick loop:      not implemented yet`
- The tick loop specified in `DESIGN.md` is absent
- `TraceWriter` (`src/trace.cpp`), `print_report` (`src/report.cpp`), and `check_against_reference` (`src/check.cpp`) exist in `sim_lib` but `src/main.cpp` does not call them

---

*Stack analysis: 2026-12-23*
