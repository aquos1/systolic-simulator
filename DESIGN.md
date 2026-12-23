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

Run this exact sequence on every iteration of while (!done) so bank transitions never race and cycle buckets stay mutually exclusive:

Complete DMA: If dma.busy, decrement dma.ticks_left. When it reaches 0, set banks[dma.target_buf_id].state = BankState::READY, add dma.bytes_in_flight to stats.bytes_from_dram, and clear dma.busy = false.
Prefetch next tile: If !dma.busy and there is a remaining tile to schedule, pick an EMPTY bank (if !config.double_buffer, only start when grid.busy == false). Set bank.state = BankState::LOADING, populate dma, and compute ticks_left = config.dram_latency + ceil(bytes / config.dram_bw_bytes_per_tick).
Dispatch grid: If !grid.busy, find a READY bank matching the next needed k_tile (or start of a new (m_tile, n_tile) output tile). Mark bank.state = BankState::COMPUTING, set grid.busy = true, and set grid.cycles_remaining (e.g., 8 for cycle-approximate tile execution).
Step grid or record stall:
If grid.busy: execute one MAC tick (grid.cycles_remaining--, stats.active_mac_cycles++). If cycles_remaining == 0, accumulate into C tile; if it was the last k_tile for (m_tile, n_tile), count drain/writeback ticks in stats.drain_cycles, release grid.busy = false, and set banks[grid.active_buf_id].state = BankState::EMPTY.
Else if dma.busy and any bank is LOADING: stats.stall_dram_wait++.
Else: stats.stall_sram_full++ (or mark done if all tiles are finished and drained).
Emit trace & advance: Record DMA, MAC, and STALL spans/counters for cycle, then stats.total_cycles++.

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
