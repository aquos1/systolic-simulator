#include "sim/matrix.hpp"

#include <stdexcept>

namespace sim {

Matrix make_matrix(int rows, int cols) {
  if (rows < 0 || cols < 0) {
    throw std::invalid_argument("matrix dimensions must be non-negative");
  }
  Matrix matrix;
  matrix.rows = rows;
  matrix.cols = cols;
  matrix.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), 0.0f);
  return matrix;
}

float& matrix_at(Matrix& matrix, int row, int col) {
  return matrix.data[static_cast<size_t>(row) * static_cast<size_t>(matrix.cols) +
                     static_cast<size_t>(col)];
}

float matrix_at(const Matrix& matrix, int row, int col) {
  return matrix.data[static_cast<size_t>(row) * static_cast<size_t>(matrix.cols) +
                     static_cast<size_t>(col)];
}

void fill_deterministic(Matrix& a, Matrix& b) {
  for (int i = 0; i < a.rows; ++i) {
    for (int j = 0; j < a.cols; ++j) {
      matrix_at(a, i, j) =
          static_cast<float>((i + 1) * 0.125 + (j + 1) * 0.03125);
    }
  }
  for (int i = 0; i < b.rows; ++i) {
    for (int j = 0; j < b.cols; ++j) {
      matrix_at(b, i, j) =
          static_cast<float>((i + 1) * 0.0625 - (j + 1) * 0.015625);
    }
  }
}

Matrix reference_matmul(const Matrix& a, const Matrix& b) {
  if (a.cols != b.rows) {
    throw std::invalid_argument("reference_matmul inner dimensions must match");
  }
  Matrix c = make_matrix(a.rows, b.cols);
  for (int i = 0; i < a.rows; ++i) {
    for (int j = 0; j < b.cols; ++j) {
      float sum = 0.0f;
      for (int p = 0; p < a.cols; ++p) {
        sum += matrix_at(a, i, p) * matrix_at(b, p, j);
      }
      matrix_at(c, i, j) = sum;
    }
  }
  return c;
}

Dram make_dram(const Matrix& a, const Matrix& b) {
  Dram dram;
  dram.a = a;
  dram.b = b;
  dram.c = make_matrix(a.rows, b.cols);
  return dram;
}

}  // namespace sim
