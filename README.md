# sim_npu

TLDR: Approximating a simulator to do matrix math - determining if the answer is right, and what limited efficiency.

Cycle-approximate C++17 simulator of an 8x8 output-stationary systolic array computing `C = A x B`.

The simulator answers two questions:

1. Did the array compute the right `C`?
2. Where did the cycles go: MAC work, drain, DRAM wait, or SRAM stall?

DRAM holds `A`, `B`, and `C`. SRAM holds two 8x8 staging banks that feed the grid. DRAM latency and bandwidth are mocked. Double buffering lets one bank load while the other computes.

This is a learning simulator. It does not model RTL, clock trees, SRAM bank conflicts, or full neural-net graphs.

## Status

The supporting library is in place: CLI parsing, matrices, 8x8 tiles, simulator state, invariants, golden matmul check, Chrome/Perfetto trace writer, and stdout reporting.

The five-step tick loop runs DMA, SRAM prefetch, dispatch, MAC/drain/stall, then trace and cycle advance. A successful run prints the stats report, writes `out.json`, and exits 0 when the golden check passes.

The behavioral spec lives in [DESIGN.md](DESIGN.md).

## Requirements

- CMake 3.16 or newer
- A C++17 compiler

## Build and test

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Run

```bash
./build/sim_npu \
  --m 64 --k 64 --n 64 \
  --dram-latency 20 \
  --dram-bw 64 \
  --double-buffer \
  --trace out.json
```

`m`, `k`, and `n` must be positive multiples of 8.

| Flag | Meaning | Default |
|------|---------|---------|
| `--m` | Rows of `A` and `C` | 64 |
| `--k` | Cols of `A` / rows of `B` | 64 |
| `--n` | Cols of `B` and `C` | 64 |
| `--dram-latency` | Fixed DRAM latency in ticks | 20 |
| `--dram-bw` | DRAM bytes per tick | 64 |
| `--double-buffer` | Use two SRAM banks | on |
| `--no-double-buffer` | Use one SRAM bank | off |
| `--trace` | Chrome/Perfetto JSON path | `out.json` |
| `--abs-tol` | Golden-check absolute tolerance | `1e-3` |
| `--help` | Show usage | |

## Intended output

Once the tick loop lands, a successful run should print:

```
Matrix: 64x64x64 | Double-buffer: ON | Grid: 8x8 (output-stationary)
Total cycles:   XXXX
Active MAC:     XXXX (XX.X%)
Drain cycles:   XXXX
Stall DRAM:     XXXX
Stall SRAM:     XXXX
Bytes from DMA: XXXXXX
Golden check:   PASS (max_abs_err=0.000000)
Trace written:  out.json
```

Open `out.json` in [ui.perfetto.dev](https://ui.perfetto.dev) to compare DMA, MAC, and STALL tracks. With double buffering on, DMA should overlap MAC more than with `--no-double-buffer`.

## Layout

```
DESIGN.md           Spec: goals, structs, tick order, invariants, CLI, trace
CMakeLists.txt      Builds sim_lib, sim_npu, and sim_tests
include/sim/        Public headers
src/                Library sources and CLI entry point
tests/              Unit tests with a small CHECK harness
```

## Non-goals

- Real RTL, Verilog, synthesis, or clock-tree timing
- Multi-threading or OS-level concurrency
- SRAM sub-bank conflicts or bus arbitration
- Arbitrary neural-net graphs, fusions, activations, or KV-cache layouts
