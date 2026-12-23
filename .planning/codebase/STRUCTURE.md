# Codebase Structure

**Analysis Date:** 2026-12-23

## Directory Layout

```
systolic/
├── CMakeLists.txt          # Sole build definition: sim_lib, sim_npu, sim_tests
├── DESIGN.md               # Spec: goals, structs, tick order, invariants, CLI, trace
├── include/
│   └── sim/                # Public headers, one per module
│       ├── types.hpp       # Shared structs, enums, constants, DMA timing
│       ├── config.hpp      # CLI parsing and validation
│       ├── matrix.hpp      # Matrix ops and reference matmul
│       ├── tiles.hpp       # Tiling and tile copy
│       ├── state.hpp       # SimState and make_state
│       ├── invariants.hpp  # Tick / end-of-run checks
│       ├── check.hpp       # Golden comparison
│       ├── trace.hpp       # TraceWriter
│       └── report.hpp      # Stdout report
├── src/                    # Implementations + CLI main
│   ├── main.cpp            # `sim_npu` entry point
│   ├── config.cpp
│   ├── matrix.cpp
│   ├── tiles.cpp
│   ├── state.cpp
│   ├── invariants.cpp
│   ├── check.cpp
│   ├── trace.cpp
│   └── report.cpp
├── tests/                  # `sim_tests` executable, custom harness
│   ├── test_harness.hpp    # CHECK macro and test declarations
│   ├── test_main.cpp       # Runner
│   ├── test_config.cpp
│   ├── test_tiles.cpp
│   ├── test_check.cpp
│   ├── test_trace.cpp
│   └── test_invariants.cpp
├── build/                  # CMake out-of-source build output (generated)
└── .planning/
    └── codebase/           # Codebase map documents
```

## Directory Purposes

**`include/sim/`:**
- Purpose: Public API of `sim_lib`
- Contains: `.hpp` files with declarations, plain structs and `inline` constants
- Key files: `include/sim/types.hpp`, `include/sim/state.hpp`

**`src/`:**
- Purpose: Implementations of `sim_lib` and the CLI
- Contains: `.cpp` files matching headers by name, plus `main.cpp`
- Key files: `src/main.cpp`, `src/state.cpp`, `src/invariants.cpp`

**`tests/`:**
- Purpose: Unit tests linked against `sim_lib`
- Contains: `test_<module>.cpp`, harness and runner
- Key files: `tests/test_harness.hpp`, `tests/test_main.cpp`

**`build/`:**
- Purpose: Generated Makefiles, objects, `libsim_lib.a`, `sim_npu`, `sim_tests`, CTest logs
- Contains: Generated files only; never edit or add source here

## Key File Locations

**Entry Points:**
- `src/main.cpp`: CLI
- `tests/test_main.cpp`: Test runner

**Configuration:**
- `CMakeLists.txt`: C++17, extensions off, `-Wall -Wextra -Wpedantic`, CTest registration
- `include/sim/types.hpp`: `SimConfig` defaults and hardware constants
- `src/config.cpp`: CLI flags, help text, validation rules

**Core Logic:**
- `include/sim/state.hpp`, `src/state.cpp`: Machine state and construction
- `src/tiles.cpp`: Schedule order and tile data movement
- `src/invariants.cpp`: Correctness rules the tick loop must satisfy
- Tick loop: not implemented; no source file exists for it

**Testing:**
- `tests/test_config.cpp`: CLI parsing
- `tests/test_tiles.cpp`: Tiling, `make_state`, `dma_ticks`
- `tests/test_check.cpp`: `reference_matmul`, golden check
- `tests/test_trace.cpp`: Trace JSON
- `tests/test_invariants.cpp`: Tick invariants

**Documentation:**
- `DESIGN.md`: Read before changing simulation behavior

## Build and Run

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/sim_npu --m 64 --k 64 --n 64 --dram-latency 20 --dram-bw 64 --double-buffer --trace out.json
```

## Naming Conventions

**Files:**
- Lowercase `snake_case`; `.hpp` headers, `.cpp` sources: `invariants.hpp` / `invariants.cpp`
- Tests: `test_<subject>.cpp`: `test_tiles.cpp`
- Planning/spec docs: `UPPERCASE.md`: `DESIGN.md`

**Directories:**
- Lowercase: `include/`, `src/`, `tests/`
- Public headers are nested under the namespace name: `include/sim/`

**Identifiers:**
- Types: `PascalCase` (`SimState`, `TraceWriter`)
- Functions, variables, fields: `snake_case` (`make_state`, `cycles_remaining`)
- Constants: `kPascalCase` (`kTileBytes`)
- Private members: trailing underscore (`events_`)
- Enumerators: `UPPER_CASE` in `BankState`, `PascalCase` in `TraceTrack`; match the enum being edited
- Namespace: `sim`; file-local helpers go in an anonymous namespace

**Includes:**
- `#pragma once` in every header
- Project includes use the `"sim/<name>.hpp"` form
- In a `.cpp`: own header, other `sim/` headers, blank line, standard headers

## Where to Add New Code

**Tick loop:**
- Declaration: `include/sim/simulator.hpp` (new file)
- Implementation: `src/simulator.cpp` (new file), operating on `SimState&` and `TraceWriter&`, returning `SimResult`
- Wiring: replace the "not implemented" output in `src/main.cpp:29-31`
- Tests: `tests/test_simulator.cpp` (new file)

**New Feature:**
- Primary code: the matching module in `src/` + `include/sim/`
- Tests: the matching `tests/test_<module>.cpp`

**New Component/Module:**
1. Add `include/sim/<name>.hpp` and `src/<name>.cpp`
2. List `src/<name>.cpp` in `add_library(sim_lib ...)` in `CMakeLists.txt` (sources are listed explicitly, no globbing)

**New Test File:**
1. Add `tests/test_<name>.cpp` defining `void test_<name>()`
2. Declare it in `tests/test_harness.hpp`
3. Call it in `tests/test_main.cpp`
4. List the file in `add_executable(sim_tests ...)` in `CMakeLists.txt`

**New Data Type or Constant:**
- Shared across modules: `include/sim/types.hpp`
- Specific to one module's API: that module's header (e.g. `ParseResult`, `TraceEvent`)

**New CLI Flag:**
1. Field with default in `SimConfig` (`include/sim/types.hpp`)
2. Parse branch and `print_help` line in `src/config.cpp`
3. Rule in `validate_config` (`src/config.cpp`)
4. Cases in `tests/test_config.cpp`

**New Stats Counter:**
- Field in `Stats` (`include/sim/types.hpp`), output line in `src/report.cpp`; if it is a cycle bucket, add it to the sum in `src/invariants.cpp:92-95`

**Utilities:**
- Shared helpers: the owning module; there is no generic utils file
- File-local helpers: anonymous namespace in the `.cpp`

## Special Directories

**`build/`:**
- Purpose: CMake build tree
- Generated: Yes
- Committed: No commits exist in the repository and there is no `.gitignore`; exclude `build/` when staging

**`.planning/`:**
- Purpose: Planning and codebase map documents
- Generated: Yes (by tooling)
- Committed: Not yet

---

*Structure analysis: 2026-12-23*
