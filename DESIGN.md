# Goals and Non Goals

Goals:

v1 is a discrete-event-style tick loop that answers two questions: 
1) Did I compute the right C?
2) Where did the cycles go (compute vs. memory wait)?

The applications of such a simulator are two-fold:

1) For my education / learning
2) To apply c++ into a simulator setting for further professional exposure

DRAM & SRAM
1) DRAM is main memory -> high latency, high capacity -> large transfers but slow to actually send data.
2) SRAM is fast cache -> low latency, low capacity -> small transfers but fast in sending data.
3) DRAM will hold A, B, C matrices. 
4) SRAM will hold a Buffer "staging area" feeding the 8 by 8 grid.

We will MOCK DRAM latency / bandwidth via a latency value & some time formula.

We will use two on chip banks, 0 & 1, so one is computing and laoding at the same time (concurrently?).

We will use a matmul to ensure our calculations are actually correct.

We will use a perfetto & chrome trace JSON tool to showcase outputs.

Non - Goals:
No real RTL / Verilog, synthesis, or clock-tree timing models.
No multi-threading or OS-level concurrency (keep the tick loop single-threaded and deterministic).
No SRAM sub-bank conflicts or bus arbitration models.
No arbitrary neural net graphs, fusions, activations, or KV-cache layouts (only C = A × B).

# Core Structs 
enum class BankState { EMPTY, LOADING, READY, COMPUTING };

struct TileCoord {
  int m_tile = 0;
  int k_tile = 0;
  int n_tile = 0;
};

struct SimConfig {
  int m = 64;
  int k = 64;
  int n = 64;
  int dram_latency = 20;      // Fixed head-start ticks before transfer completes
  int dram_bw_bytes_per_tick = 64;
  bool double_buffer = true;
  double abs_tol = 1e-3;
  std::string trace_path = "out.json";
};

struct DmaSlot {
  bool busy = false;
  int ticks_left = 0;
  int target_buf_id = -1;     // 0 or 1
  TileCoord tile{};
  int bytes_in_flight = 0;
};

struct BufferBank {
  BankState state = BankState::EMPTY;
  TileCoord tile{};
  std::vector<float> a_tile;  // Flattened 8x8 A sub-tile
  std::vector<float> b_tile;  // Flattened 8x8 B sub-tile
};

struct SystolicGrid {
  static constexpr int kDim = 8;
  bool busy = false;
  int active_buf_id = -1;
  TileCoord current_tile{};
  int cycles_remaining = 0;
  std::vector<float> acc;     // 8x8 accumulators for current (m_tile, n_tile)
};

struct Stats {
  uint64_t total_cycles = 0;
  uint64_t active_mac_cycles = 0;
  uint64_t drain_cycles = 0;
  uint64_t stall_dram_wait = 0;
  uint64_t stall_sram_full = 0;
  uint64_t bytes_from_dram = 0;
};

# Tick Order

Run these five steps in order on every iteration of `while (!state.done)`.

1. Complete DMA: If `dma.busy`, decrement `dma.ticks_left`. When `dma.ticks_left <= 0`, copy A and B tiles for `dma.tile` from DRAM into the target bank, set that bank `READY`, add `dma.bytes_in_flight` to `stats.bytes_from_dram`, increment `completed_dma_transfers`, and clear the DMA slot. A transfer issued on tick T is first decremented on tick T+1 and becomes READY on tick T + `dma_ticks(config)`.
2. Prefetch: If `!dma.busy` and `schedule.next_prefetch < schedule.total_tiles`, start a load. With double buffering, any `EMPTY` bank may load, including while the grid is busy or draining. With `--no-double-buffer`, all banks must be `EMPTY` and the grid must be neither busy nor draining. Pick the lowest-index `EMPTY` bank, mark it `LOADING`, fill the DMA slot with `ticks_left = dma_ticks(config)` and `bytes_in_flight = kTileBytes`, then increment `schedule.next_prefetch`. Tile data is copied at DMA completion, not at issue.
3. Dispatch: If `!grid.busy && !grid.draining`, find the `READY` bank whose tile equals `tile_from_index(schedule.next_compute)`. Mark it `COMPUTING`, set `grid.busy`, `grid.cycles_remaining = kMacCycles`, and increment `schedule.next_compute`. A bank that became READY in step 1 of this same tick may be dispatched now.
4. Step grid or record stall: Exactly one branch runs. If `grid.busy`, this is a MAC tick: add the current `p` products from the computing bank into `acc`, decrement `cycles_remaining`, and increment `active_mac_cycles`. When MAC ends on a non-final `k_tile`, release the bank and keep `acc`. When MAC ends on the last `k_tile`, start `kDrainCycles` drain ticks and keep the bank `COMPUTING`. Else if `grid.draining`, count one drain tick; on the last drain tick write `C` from `acc`, zero `acc`, and release the bank. Else if `dma.busy`, increment `stall_dram_wait`. Else increment `stall_sram_full`.
5. Emit trace & advance: Record the DMA slice and the step-4 bucket for this cycle, increment `total_cycles` and `cycle`, then set `done` if every tile has been dispatched and the grid and DMA are idle.

# Invariants
Assert these in unit tests and debug builds on every run:

Math correctness: Final matrix C matches naive triple-loop reference_matmul(A, B) within config.abs_tol.
No silent overlap: No bank can be LOADING and COMPUTING simultaneously; dma.target_buf_id != grid.active_buf_id whenever both are active.
Accounting adds up: Every tick is accounted for (total_cycles == active_mac_cycles + drain_cycles + stall_dram_wait + stall_sram_full once termination accounting is finalized).
Determinism: Running the exact same CLI command twice produces byte-for-byte identical Stats and trace JSON.
Bounds & lifecycle: dma.ticks_left >= 0, bytes_from_dram equals exact bytes of all completed DMA transfers, and acc resets cleanly between (m_tile, n_tile) output tiles.

# CLI and Outputs

Input Flags
./sim_npu \
  --m 64 --k 64 --n 64 \
  --dram-latency 20 \
  --dram-bw 64 \
  --double-buffer \
  --trace out.json

Stdout Contract
Matrix: 64x64x64 | Double-buffer: ON | Grid: 8x8 (output-stationary)
Total cycles:   XXXX
Active MAC:     XXXX (XX.X%)
Drain cycles:   XXXX
Stall DRAM:     XXXX
Stall SRAM:     XXXX
Bytes from DMA: XXXXXX
Golden check:   PASS (max_abs_err=0.000000)
Trace written:  out.json

# Trace JSON Output
Emit a Chrome Trace / Perfetto-compatible JSON file ({"displayTimeUnit": "ns", "traceEvents": [...]}) with ph: "X" (complete) or ph: "B"/"E" events grouped into three lanes/processes or tracks:
DMA (active transfers from step 1–2)
MAC (active compute ticks from step 4)
STALL (DRAM_WAIT and SRAM_FULL intervals from step 4)
Each event uses integer cycle timestamps (ts, dur) so loading out.json into ui.perfetto.dev immediately shows whether --double-buffer actually hides DMA behind MAC.
