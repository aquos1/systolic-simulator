#include "sim/invariants.hpp"

#include <cassert>
#include <iostream>
#include <string>

namespace sim {
namespace {

InvariantResult fail(const std::string& error) {
  InvariantResult result;
  result.ok = false;
  result.error = error;
  return result;
}

bool valid_buf_id(int id) { return id == 0 || id == 1; }

}  // namespace

InvariantResult check_tick_invariants(const SimState& state) {
  if (static_cast<int>(state.grid.acc.size()) != kTileElems) {
    return fail("acc must hold 64 floats");
  }
  if (state.dma.ticks_left < 0) {
    return fail("dma.ticks_left must be >= 0");
  }
  if (state.stats.bytes_from_dram !=
      state.completed_dma_transfers * static_cast<uint64_t>(kTileBytes)) {
    return fail("bytes_from_dram must equal completed DMA transfer bytes");
  }

  int computing_banks = 0;
  for (int i = 0; i < kBankCount; ++i) {
    const BufferBank& bank = state.banks[static_cast<size_t>(i)];
    if (static_cast<int>(bank.a_tile.size()) != kTileElems ||
        static_cast<int>(bank.b_tile.size()) != kTileElems) {
      return fail("SRAM tiles must be 8x8");
    }
    if (bank.state == BankState::COMPUTING) {
      ++computing_banks;
    }
  }
  if (computing_banks > 1) {
    return fail("at most one bank may be COMPUTING");
  }

  if (state.dma.busy) {
    if (!valid_buf_id(state.dma.target_buf_id)) {
      return fail("dma.target_buf_id must be 0 or 1 while busy");
    }
    const BankState dma_bank =
        state.banks[static_cast<size_t>(state.dma.target_buf_id)].state;
    if (dma_bank == BankState::COMPUTING) {
      return fail("bank cannot be LOADING and COMPUTING");
    }
    if (dma_bank != BankState::LOADING) {
      return fail("DMA target bank must be LOADING");
    }
  }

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

  if (state.dma.busy && grid_active &&
      state.dma.target_buf_id == state.grid.active_buf_id) {
    return fail("dma.target_buf_id must differ from grid.active_buf_id");
  }

  if (!state.config.double_buffer && state.dma.busy && grid_active) {
    return fail("single-buffer mode cannot overlap DMA with MAC or drain");
  }

  return {};
}

InvariantResult check_finished_invariants(const SimState& state,
                                          const CheckResult& check) {
  InvariantResult tick = check_tick_invariants(state);
  if (!tick.ok) {
    return tick;
  }
  if (!state.done) {
    return fail("finished run must set done");
  }
  if (!check.pass) {
    return fail("golden check must PASS");
  }
  const uint64_t accounted = state.stats.active_mac_cycles +
                             state.stats.drain_cycles +
                             state.stats.stall_dram_wait +
                             state.stats.stall_sram_full;
  if (state.stats.total_cycles != accounted) {
    return fail("cycle accounting identity failed");
  }
  if (state.dma.busy || state.grid.busy || state.grid.draining) {
    return fail("finished run must leave DMA and grid idle");
  }
  for (int i = 0; i < kBankCount; ++i) {
    if (state.banks[static_cast<size_t>(i)].state != BankState::EMPTY) {
      return fail("finished run must leave every bank EMPTY");
    }
  }
  if (state.completed_dma_transfers !=
      static_cast<uint64_t>(state.schedule.total_tiles)) {
    return fail("completed DMA transfers must equal total tiles");
  }
  return {};
}

void assert_tick_invariants(const SimState& state) {
#ifndef NDEBUG
  const InvariantResult result = check_tick_invariants(state);
  if (!result.ok) {
    std::cerr << result.error << "\n";
  }
  assert(result.ok);
#else
  (void)state;
#endif
}

}  // namespace sim
