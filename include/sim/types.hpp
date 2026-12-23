#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sim {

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
  int dram_latency = 20;  // Fixed head-start ticks before transfer completes
  int dram_bw_bytes_per_tick = 64;
  bool double_buffer = true;
  double abs_tol = 1e-3;
  std::string trace_path = "out.json";
};

struct DmaSlot {
  bool busy = false;
  int ticks_left = 0;
  int target_buf_id = -1;  // 0 or 1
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
  bool draining = false;
  int active_buf_id = -1;
  TileCoord current_tile{};
  int cycles_remaining = 0;
  int drain_remaining = 0;
  std::vector<float> acc;  // 8x8 accumulators for current (m_tile, n_tile)
};

struct Stats {
  uint64_t total_cycles = 0;
  uint64_t active_mac_cycles = 0;
  uint64_t drain_cycles = 0;
  uint64_t stall_dram_wait = 0;
  uint64_t stall_sram_full = 0;
  uint64_t bytes_from_dram = 0;
};

struct Matrix {
  int rows = 0;
  int cols = 0;
  std::vector<float> data;  // row-major
};

struct Dram {
  Matrix a;
  Matrix b;
  Matrix c;
};

struct TileShape {
  int m_tiles = 0;
  int k_tiles = 0;
  int n_tiles = 0;
};

struct ScheduleCursor {
  int next_prefetch = 0;
  int next_compute = 0;
  int total_tiles = 0;
};

struct CheckResult {
  bool pass = false;
  float max_abs_err = 0.0f;
};

struct SimResult {
  Stats stats;
  CheckResult check;
};

inline constexpr int kTileDim = SystolicGrid::kDim;
inline constexpr int kTileElems = kTileDim * kTileDim;
inline constexpr int kTileBytes =
    2 * kTileDim * kTileDim * static_cast<int>(sizeof(float));
inline constexpr int kMacCycles = kTileDim;
inline constexpr int kDrainCycles = kTileDim;
inline constexpr int kBankCount = 2;

inline int dma_transfer_ticks(const SimConfig& config) {
  const int bw = config.dram_bw_bytes_per_tick;
  return (kTileBytes + bw - 1) / bw;
}

inline int dma_ticks(const SimConfig& config) {
  return config.dram_latency + dma_transfer_ticks(config);
}

}  // namespace sim
