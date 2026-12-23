#include "test_harness.hpp"

#include "sim/config.hpp"
#include "sim/matrix.hpp"
#include "sim/state.hpp"
#include "sim/tiles.hpp"

#include <vector>

void test_tiles() {
  sim::SimConfig config;
  config.m = 16;
  config.k = 16;
  config.n = 16;

  sim::Matrix a = sim::make_matrix(16, 16);
  sim::Matrix b = sim::make_matrix(16, 16);
  sim::fill_deterministic(a, b);

  const sim::TileShape shape = sim::tile_shape(config);
  CHECK(shape.m_tiles == 2);
  CHECK(shape.k_tiles == 2);
  CHECK(shape.n_tiles == 2);
  CHECK(sim::tile_count(shape) == 8);

  const sim::TileCoord tile = sim::tile_from_index(5, shape);
  CHECK(sim::tile_index(tile, shape) == 5);

  std::vector<float> a_tile;
  std::vector<float> b_tile;
  sim::extract_a_tile(a, tile, a_tile);
  sim::extract_b_tile(b, tile, b_tile);
  CHECK(a_tile.size() == 64);
  CHECK(b_tile.size() == 64);

  const int a_row = tile.m_tile * 8;
  const int a_col = tile.k_tile * 8;
  CHECK(a_tile[0] == sim::matrix_at(a, a_row, a_col));
  CHECK(a_tile[63] == sim::matrix_at(a, a_row + 7, a_col + 7));

  sim::Matrix c = sim::make_matrix(16, 16);
  std::vector<float> acc(64);
  for (int i = 0; i < 64; ++i) {
    acc[static_cast<size_t>(i)] = static_cast<float>(i);
  }
  sim::write_c_tile(c, tile, acc);
  CHECK(sim::matrix_at(c, tile.m_tile * 8, tile.n_tile * 8) == 0.0f);
  CHECK(sim::matrix_at(c, tile.m_tile * 8 + 7, tile.n_tile * 8 + 7) == 63.0f);

  sim::SimState state = sim::make_state(config, a, b);
  CHECK(state.banks[0].a_tile.size() == 64);
  CHECK(state.grid.acc.size() == 64);
  CHECK(state.schedule.total_tiles == 8);
  CHECK(sim::kTileBytes == 512);
  CHECK(sim::dma_ticks(config) ==
        config.dram_latency + (sim::kTileBytes + config.dram_bw_bytes_per_tick - 1) /
                                  config.dram_bw_bytes_per_tick);
}
