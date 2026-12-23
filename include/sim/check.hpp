#pragma once

#include "sim/types.hpp"

namespace sim {

inline constexpr double kRelTol = 1e-5;

// Returns pass = false (max_abs_err = infinity) when C is empty, has the wrong
// shape or data size, or contains or is compared against a non-finite value.
// An element passes when |c - golden| <= abs_tol + kRelTol * |golden|.
// Throws std::invalid_argument for malformed A/B or a negative or non-finite
// abs_tol.
CheckResult check_against_reference(const Matrix& c, const Matrix& a,
                                    const Matrix& b, double abs_tol);

}  // namespace sim
