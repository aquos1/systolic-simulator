#pragma once

#include "sim/types.hpp"

namespace sim {

CheckResult check_against_reference(const Matrix& c, const Matrix& a,
                                    const Matrix& b, double abs_tol);

}  // namespace sim
