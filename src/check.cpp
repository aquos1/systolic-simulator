#include "sim/check.hpp"

#include "sim/matrix.hpp"

#include <cmath>
#include <stdexcept>

namespace sim {

CheckResult check_against_reference(const Matrix& c, const Matrix& a,
                                    const Matrix& b, double abs_tol) {
  const Matrix golden = reference_matmul(a, b);
  if (c.rows != golden.rows || c.cols != golden.cols) {
    throw std::invalid_argument("C shape must match A x B");
  }

  CheckResult result;
  result.max_abs_err = 0.0f;
  for (size_t i = 0; i < c.data.size(); ++i) {
    const float err = std::fabs(c.data[i] - golden.data[i]);
    if (err > result.max_abs_err) {
      result.max_abs_err = err;
    }
  }
  result.pass = static_cast<double>(result.max_abs_err) <= abs_tol;
  return result;
}

}  // namespace sim
