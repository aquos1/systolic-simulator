#include "sim/tiles.hpp"

#include "sim/matrix.hpp"

#include <stdexcept>

namespace sim {
namespace {

void require_tile_vector(const std::vector<float>& tile, const char* name) {
  if (static_cast<int>(tile.size()) != kTileElems) {
    throw std::invalid_argument(std::string(name) + " must have 64 elements");
  }
}

}  // namespace

TileShape tile_shape(const SimConfig& config) {
  TileShape shape;
  shape.m_tiles = config.m / kTileDim;
  shape.k_tiles = config.k / kTileDim;
  shape.n_tiles = config.n / kTileDim;
  return shape;
}

int tile_count(const TileShape& shape) {
  return shape.m_tiles * shape.n_tiles * shape.k_tiles;
}

int tile_index(const TileCoord& tile, const TileShape& shape) {
  return ((tile.m_tile * shape.n_tiles) + tile.n_tile) * shape.k_tiles +
         tile.k_tile;
}

TileCoord tile_from_index(int index, const TileShape& shape) {
  TileCoord tile;
  tile.k_tile = index % shape.k_tiles;
  const int rest = index / shape.k_tiles;
  tile.n_tile = rest % shape.n_tiles;
  tile.m_tile = rest / shape.n_tiles;
  return tile;
}

void extract_a_tile(const Matrix& a, const TileCoord& tile,
                    std::vector<float>& out) {
  out.assign(kTileElems, 0.0f);
  const int row0 = tile.m_tile * kTileDim;
  const int col0 = tile.k_tile * kTileDim;
  for (int r = 0; r < kTileDim; ++r) {
    for (int c = 0; c < kTileDim; ++c) {
      out[static_cast<size_t>(r * kTileDim + c)] =
          matrix_at(a, row0 + r, col0 + c);
    }
  }
}

void extract_b_tile(const Matrix& b, const TileCoord& tile,
                    std::vector<float>& out) {
  out.assign(kTileElems, 0.0f);
  const int row0 = tile.k_tile * kTileDim;
  const int col0 = tile.n_tile * kTileDim;
  for (int r = 0; r < kTileDim; ++r) {
    for (int c = 0; c < kTileDim; ++c) {
      out[static_cast<size_t>(r * kTileDim + c)] =
          matrix_at(b, row0 + r, col0 + c);
    }
  }
}

void write_c_tile(Matrix& c, const TileCoord& tile,
                  const std::vector<float>& acc) {
  require_tile_vector(acc, "acc");
  const int row0 = tile.m_tile * kTileDim;
  const int col0 = tile.n_tile * kTileDim;
  for (int r = 0; r < kTileDim; ++r) {
    for (int cidx = 0; cidx < kTileDim; ++cidx) {
      matrix_at(c, row0 + r, col0 + cidx) =
          acc[static_cast<size_t>(r * kTileDim + cidx)];
    }
  }
}

}  // namespace sim
