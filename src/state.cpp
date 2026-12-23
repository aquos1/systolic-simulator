#include "sim/state.hpp"

#include "sim/config.hpp"
#include "sim/matrix.hpp"
#include "sim/tiles.hpp"

#include <stdexcept>

namespace sim {

SimState make_state(const SimConfig& config, const Matrix& a, const Matrix& b) {
  const std::string error = validate_config(config);
  if (!error.empty()) {
    throw std::invalid_argument(error);
  }
  if (a.rows != config.m || a.cols != config.k) {
    throw std::invalid_argument("A shape must be m x k");
  }
  if (b.rows != config.k || b.cols != config.n) {
    throw std::invalid_argument("B shape must be k x n");
  }

  SimState state;
  state.config = config;
  state.dram = make_dram(a, b);
  for (BufferBank& bank : state.banks) {
    bank.state = BankState::EMPTY;
    bank.a_tile.assign(kTileElems, 0.0f);
    bank.b_tile.assign(kTileElems, 0.0f);
  }
  state.grid.acc.assign(kTileElems, 0.0f);
  const TileShape shape = tile_shape(config);
  state.schedule.total_tiles = tile_count(shape);
  return state;
}

}  // namespace sim
