#pragma once

#include "sim/types.hpp"

#include <array>
#include <cstdint>

namespace sim {

struct SimState {
  SimConfig config;
  Dram dram;
  std::array<BufferBank, kBankCount> banks;
  DmaSlot dma;
  SystolicGrid grid;
  Stats stats;
  ScheduleCursor schedule;
  uint64_t cycle = 0;
  uint64_t completed_dma_transfers = 0;
  bool done = false;
};

// Builds a ready-to-run state. Throws std::invalid_argument on bad config or
// matrix shapes that do not match config / the 8x8 tile grid.
SimState make_state(const SimConfig& config, const Matrix& a, const Matrix& b);

}  // namespace sim
