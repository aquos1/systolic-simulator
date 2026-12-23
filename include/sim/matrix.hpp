#pragma once

#include "sim/types.hpp"

namespace sim {

Matrix make_matrix(int rows, int cols);
float& matrix_at(Matrix& matrix, int row, int col);
float matrix_at(const Matrix& matrix, int row, int col);

void fill_deterministic(Matrix& a, Matrix& b);
Matrix reference_matmul(const Matrix& a, const Matrix& b);
Dram make_dram(const Matrix& a, const Matrix& b);

}  // namespace sim
