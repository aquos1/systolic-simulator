#pragma once

#include "sim/types.hpp"

#include <vector>

namespace sim {

TileShape tile_shape(const SimConfig& config);
int tile_count(const TileShape& shape);
int tile_index(const TileCoord& tile, const TileShape& shape);
TileCoord tile_from_index(int index, const TileShape& shape);

void extract_a_tile(const Matrix& a, const TileCoord& tile,
                    std::vector<float>& out);
void extract_b_tile(const Matrix& b, const TileCoord& tile,
                    std::vector<float>& out);
void write_c_tile(Matrix& c, const TileCoord& tile,
                  const std::vector<float>& acc);

}  // namespace sim
