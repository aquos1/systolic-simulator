#include "test_harness.hpp"

#include "sim/check.hpp"
#include "sim/matrix.hpp"

#include <limits>

void test_check() {
  sim::Matrix a = sim::make_matrix(2, 3);
  sim::Matrix b = sim::make_matrix(3, 2);
  // A = [[1, 2, 3], [4, 5, 6]]
  // B = [[7, 8], [9, 10], [11, 12]]
  // C = [[58, 64], [139, 154]]
  sim::matrix_at(a, 0, 0) = 1;
  sim::matrix_at(a, 0, 1) = 2;
  sim::matrix_at(a, 0, 2) = 3;
  sim::matrix_at(a, 1, 0) = 4;
  sim::matrix_at(a, 1, 1) = 5;
  sim::matrix_at(a, 1, 2) = 6;
  sim::matrix_at(b, 0, 0) = 7;
  sim::matrix_at(b, 0, 1) = 8;
  sim::matrix_at(b, 1, 0) = 9;
  sim::matrix_at(b, 1, 1) = 10;
  sim::matrix_at(b, 2, 0) = 11;
  sim::matrix_at(b, 2, 1) = 12;

  const sim::Matrix c = sim::reference_matmul(a, b);
  CHECK(c.rows == 2);
  CHECK(c.cols == 2);
  CHECK(sim::matrix_at(c, 0, 0) == 58.0f);
  CHECK(sim::matrix_at(c, 0, 1) == 64.0f);
  CHECK(sim::matrix_at(c, 1, 0) == 139.0f);
  CHECK(sim::matrix_at(c, 1, 1) == 154.0f);

  const sim::CheckResult pass = sim::check_against_reference(c, a, b, 1e-6);
  CHECK(pass.pass);
  CHECK(pass.max_abs_err == 0.0f);

  sim::Matrix bad = c;
  sim::matrix_at(bad, 0, 0) = 0.0f;
  const sim::CheckResult fail = sim::check_against_reference(bad, a, b, 1e-3);
  CHECK(!fail.pass);
  CHECK(fail.max_abs_err > 1.0f);

  sim::Matrix nan_c = c;
  sim::matrix_at(nan_c, 0, 0) = std::numeric_limits<float>::quiet_NaN();
  const sim::CheckResult nan_fail =
      sim::check_against_reference(nan_c, a, b, 1e-3);
  CHECK(!nan_fail.pass);

  sim::Matrix empty = c;
  empty.data.clear();
  const sim::CheckResult empty_fail =
      sim::check_against_reference(empty, a, b, 1e-3);
  CHECK(!empty_fail.pass);
}
