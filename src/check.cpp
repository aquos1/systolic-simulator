#include "sim/check.hpp"

#include "sim/matrix.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace sim {
namespace {

bool has_consistent_size(const Matrix& matrix) {
  return matrix.rows >= 0 && matrix.cols >= 0 &&
         matrix.data.size() == static_cast<size_t>(matrix.rows) *
                                   static_cast<size_t>(matrix.cols);
}

CheckResult failed_check() {
  CheckResult result;
  result.pass = false;
  result.max_abs_err = std::numeric_limits<float>::infinity();
  return result;
}

}  // namespace

CheckResult check_against_reference(const Matrix& c, const Matrix& a,
                                    const Matrix& b, double abs_tol) {
  if (!std::isfinite(abs_tol) || abs_tol < 0.0) {
    throw std::invalid_argument("abs_tol must be finite and non-negative");
  }
  if (!has_consistent_size(a) || !has_consistent_size(b)) {
    throw std::invalid_argument("A and B data must match their rows and cols");
  }
  if (a.cols != b.rows) {
    throw std::invalid_argument("A cols must equal B rows");
  }
  if (c.rows != a.rows || c.cols != b.cols || !has_consistent_size(c) ||
      c.data.empty()) {
    return failed_check();
  }

  const Matrix golden = reference_matmul(a, b);
  CheckResult result;
  result.pass = true;
  result.max_abs_err = 0.0f;
  for (size_t i = 0; i < golden.data.size(); ++i) {
    const float c_val = c.data[i];
    const float g_val = golden.data[i];
    if (!std::isfinite(c_val) || !std::isfinite(g_val)) {
      return failed_check();
    }
    const double err =
        std::fabs(static_cast<double>(c_val) - static_cast<double>(g_val));
    if (err > static_cast<double>(result.max_abs_err)) {
      result.max_abs_err = static_cast<float>(err);
    }
    const double bound =
        abs_tol + kRelTol * std::fabs(static_cast<double>(g_val));
    if (err > bound) {
      result.pass = false;
    }
  }
  return result;
}

}  // namespace sim
