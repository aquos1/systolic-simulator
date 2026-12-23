cmake_minimum_required(VERSION 3.16)
project(sim_npu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(sim_lib
  src/config.cpp
  src/matrix.cpp
  src/tiles.cpp
  src/state.cpp
  src/check.cpp
  src/trace.cpp
  src/invariants.cpp
  src/report.cpp
  src/simulator.cpp
)
target_include_directories(sim_lib PUBLIC include)
target_compile_options(sim_lib PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)

add_executable(sim_npu src/main.cpp)
target_link_libraries(sim_npu PRIVATE sim_lib)
target_compile_options(sim_npu PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)

enable_testing()
add_executable(sim_tests
  tests/test_main.cpp
  tests/test_config.cpp
  tests/test_tiles.cpp
  tests/test_check.cpp
  tests/test_trace.cpp
  tests/test_invariants.cpp
  tests/test_simulator.cpp
)
target_link_libraries(sim_tests PRIVATE sim_lib)
target_include_directories(sim_tests PRIVATE tests)
target_compile_options(sim_tests PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)
add_test(NAME sim_tests COMMAND sim_tests)
