#include "sim/simulator.hpp"

#include "sim/check.hpp"
#include "sim/invariants.hpp"
#include "sim/tiles.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace sim {
namespace {

enum class Activity { Mac, Drain, DramWait, SramFull };

struct Lane {
  bool open = false;
  std::string name;
  int64_t start = 0;
};

bool same_tile(const TileCoord& a, const TileCoord& b) {
  return a.m_tile == b.m_tile && a.k_tile == b.k_tile && a.n_tile == b.n_tile;
}

bool grid_idle(const SimState& state) {
  return !state.grid.busy && !state.grid.draining;
}

bool all_banks_empty(const SimState& state) {
  for (const BufferBank& bank : state.banks) {
    if (bank.state != BankState::EMPTY) {
      return false;
    }
  }
  return true;
}

int find_empty_bank(const SimState& state) {
  for (int i = 0; i < kBankCount; ++i) {
    if (state.banks[static_cast<size_t>(i)].state == BankState::EMPTY) {
      return i;
    }
  }
  return -1;
}

void poison_bank(BufferBank& bank) {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  bank.a_tile.assign(static_cast<size_t>(kTileElems), nan);
  bank.b_tile.assign(static_cast<size_t>(kTileElems), nan);
}

void release_bank(SimState& state) {
  BufferBank& bank =
      state.banks[static_cast<size_t>(state.grid.active_buf_id)];
  bank.state = BankState::EMPTY;
  poison_bank(bank);
  state.grid.active_buf_id = -1;
}

void close_lane(Lane& lane, TraceWriter& trace, TraceTrack track,
                int64_t cycle) {
  if (!lane.open) {
    return;
  }
  trace.add_complete(track, lane.name, lane.start, cycle - lane.start);
  lane.open = false;
  lane.name.clear();
}

void set_lane(Lane& lane, TraceWriter& trace, TraceTrack track,
              const std::string& name, int64_t cycle) {
  if (lane.open && lane.name == name && !name.empty()) {
    return;
  }
  close_lane(lane, trace, track, cycle);
  if (!name.empty()) {
    lane.open = true;
    lane.name = name;
    lane.start = cycle;
  }
}

std::string tile_tag(const TileCoord& tile) {
  return "m" + std::to_string(tile.m_tile) + " n" +
         std::to_string(tile.n_tile) + " k" + std::to_string(tile.k_tile);
}

void complete_dma(SimState& state, Lane& dma_lane, TraceWriter& trace) {
  if (!state.dma.busy) {
    return;
  }
  --state.dma.ticks_left;
  if (state.dma.ticks_left > 0) {
    return;
  }

  BufferBank& bank =
      state.banks[static_cast<size_t>(state.dma.target_buf_id)];
  extract_a_tile(state.dram.a, state.dma.tile, bank.a_tile);
  extract_b_tile(state.dram.b, state.dma.tile, bank.b_tile);
  bank.state = BankState::READY;
  bank.tile = state.dma.tile;
  state.stats.bytes_from_dram +=
      static_cast<uint64_t>(state.dma.bytes_in_flight);
  ++state.completed_dma_transfers;
  close_lane(dma_lane, trace, TraceTrack::Dma,
             static_cast<int64_t>(state.cycle));
  state.dma.busy = false;
  state.dma.target_buf_id = -1;
  state.dma.ticks_left = 0;
  state.dma.bytes_in_flight = 0;
}

void prefetch(SimState& state, Lane& dma_lane) {
  if (state.dma.busy ||
      state.schedule.next_prefetch >= state.schedule.total_tiles) {
    return;
  }
  if (state.config.double_buffer) {
    if (find_empty_bank(state) < 0) {
      return;
    }
  } else if (!all_banks_empty(state) || !grid_idle(state)) {
    return;
  }

  const int buf = find_empty_bank(state);
  if (buf < 0) {
    return;
  }

  const TileShape shape = tile_shape(state.config);
  const TileCoord tile =
      tile_from_index(state.schedule.next_prefetch, shape);
  BufferBank& bank = state.banks[static_cast<size_t>(buf)];
  bank.state = BankState::LOADING;
  bank.tile = tile;
  poison_bank(bank);

  state.dma.busy = true;
  state.dma.target_buf_id = buf;
  state.dma.tile = tile;
  state.dma.bytes_in_flight = kTileBytes;
  state.dma.ticks_left = dma_ticks(state.config);
  dma_lane.open = true;
  dma_lane.start = static_cast<int64_t>(state.cycle);
  dma_lane.name = "DMA " + tile_tag(tile) + " -> bank" + std::to_string(buf);
  ++state.schedule.next_prefetch;
}

void dispatch(SimState& state) {
  if (!grid_idle(state) ||
      state.schedule.next_compute >= state.schedule.total_tiles) {
    return;
  }

  const TileShape shape = tile_shape(state.config);
  const TileCoord needed =
      tile_from_index(state.schedule.next_compute, shape);
  int buf = -1;
  for (int i = 0; i < kBankCount; ++i) {
    const BufferBank& bank = state.banks[static_cast<size_t>(i)];
    if (bank.state == BankState::READY && same_tile(bank.tile, needed)) {
      buf = i;
      break;
    }
  }
  if (buf < 0) {
    return;
  }

  BufferBank& bank = state.banks[static_cast<size_t>(buf)];
  bank.state = BankState::COMPUTING;
  state.grid.busy = true;
  state.grid.active_buf_id = buf;
  state.grid.current_tile = bank.tile;
  state.grid.cycles_remaining = kMacCycles;
  ++state.schedule.next_compute;
}

void mac_tick(SimState& state) {
  const int p = kMacCycles - state.grid.cycles_remaining;
  const BufferBank& bank =
      state.banks[static_cast<size_t>(state.grid.active_buf_id)];
  for (int i = 0; i < kTileDim; ++i) {
    for (int j = 0; j < kTileDim; ++j) {
      const float a =
          bank.a_tile[static_cast<size_t>(i * kTileDim + p)];
      const float b =
          bank.b_tile[static_cast<size_t>(p * kTileDim + j)];
      state.grid.acc[static_cast<size_t>(i * kTileDim + j)] += a * b;
    }
  }
}

Activity step_grid(SimState& state) {
  const TileShape shape = tile_shape(state.config);
  if (state.grid.busy) {
    mac_tick(state);
    --state.grid.cycles_remaining;
    ++state.stats.active_mac_cycles;
    if (state.grid.cycles_remaining == 0) {
      state.grid.busy = false;
      if (state.grid.current_tile.k_tile + 1 < shape.k_tiles) {
        release_bank(state);
      } else {
        state.grid.draining = true;
        state.grid.drain_remaining = kDrainCycles;
      }
    }
    return Activity::Mac;
  }
  if (state.grid.draining) {
    --state.grid.drain_remaining;
    ++state.stats.drain_cycles;
    if (state.grid.drain_remaining == 0) {
      write_c_tile(state.dram.c, state.grid.current_tile, state.grid.acc);
      state.grid.acc.assign(static_cast<size_t>(kTileElems), 0.0f);
      release_bank(state);
      state.grid.draining = false;
    }
    return Activity::Drain;
  }
  if (state.dma.busy) {
    ++state.stats.stall_dram_wait;
    return Activity::DramWait;
  }
  ++state.stats.stall_sram_full;
  return Activity::SramFull;
}

bool work_finished(const SimState& state) {
  return state.schedule.next_compute == state.schedule.total_tiles &&
         grid_idle(state) && !state.dma.busy;
}

uint64_t watchdog_limit(const SimState& state) {
  const TileShape shape = tile_shape(state.config);
  const uint64_t tiles = static_cast<uint64_t>(state.schedule.total_tiles);
  const uint64_t outputs =
      static_cast<uint64_t>(shape.m_tiles) * static_cast<uint64_t>(shape.n_tiles);
  const uint64_t dma = static_cast<uint64_t>(dma_ticks(state.config));
  return tiles * (dma + static_cast<uint64_t>(kMacCycles)) +
         outputs * static_cast<uint64_t>(kDrainCycles) + 1024;
}

void require_invariants(const SimState& state) {
  const InvariantResult result = check_tick_invariants(state);
  if (!result.ok) {
    throw std::logic_error(result.error);
  }
}

}  // namespace

SimResult run_simulation(SimState& state, TraceWriter& trace) {
  Lane dma_lane;
  Lane mac_lane;
  Lane stall_lane;
  const uint64_t limit = watchdog_limit(state);

  while (!state.done) {
    if (state.stats.total_cycles > limit) {
      throw std::logic_error("tick loop exceeded watchdog limit");
    }

    complete_dma(state, dma_lane, trace);
    prefetch(state, dma_lane);
    dispatch(state);
    const Activity activity = step_grid(state);

    const int64_t cycle = static_cast<int64_t>(state.cycle);
    if (activity == Activity::Mac) {
      set_lane(mac_lane, trace, TraceTrack::Mac,
               "MAC " + tile_tag(state.grid.current_tile), cycle);
      set_lane(stall_lane, trace, TraceTrack::Stall, "", cycle);
    } else if (activity == Activity::Drain) {
      set_lane(mac_lane, trace, TraceTrack::Mac,
               "DRAIN m" + std::to_string(state.grid.current_tile.m_tile) +
                   " n" + std::to_string(state.grid.current_tile.n_tile),
               cycle);
      set_lane(stall_lane, trace, TraceTrack::Stall, "", cycle);
    } else if (activity == Activity::DramWait) {
      set_lane(mac_lane, trace, TraceTrack::Mac, "", cycle);
      set_lane(stall_lane, trace, TraceTrack::Stall, "DRAM_WAIT", cycle);
    } else {
      set_lane(mac_lane, trace, TraceTrack::Mac, "", cycle);
      set_lane(stall_lane, trace, TraceTrack::Stall, "SRAM_FULL", cycle);
    }

    ++state.cycle;
    ++state.stats.total_cycles;
    state.done = work_finished(state);
    require_invariants(state);
  }

  const int64_t end = static_cast<int64_t>(state.cycle);
  close_lane(dma_lane, trace, TraceTrack::Dma, end);
  close_lane(mac_lane, trace, TraceTrack::Mac, end);
  close_lane(stall_lane, trace, TraceTrack::Stall, end);

  SimResult result;
  result.stats = state.stats;
  result.check = check_against_reference(state.dram.c, state.dram.a,
                                         state.dram.b, state.config.abs_tol);
  return result;
}

}  // namespace sim
