#include "test_harness.hpp"

int main() {
  test_config();
  test_tiles();
  test_check();
  test_trace();
  test_invariants();
  test_simulator();
  if (g_test_fails != 0) {
    std::cerr << g_test_fails << " check(s) failed\n";
    return 1;
  }
  std::cout << "all tests passed\n";
  return 0;
}
