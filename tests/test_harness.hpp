#pragma once

#include <iostream>
#include <string>

inline int g_test_fails = 0;

inline void check(bool cond, const char* expr, const char* file, int line) {
  if (!cond) {
    ++g_test_fails;
    std::cerr << file << ":" << line << " CHECK failed: " << expr << "\n";
  }
}

#define CHECK(cond) check(static_cast<bool>(cond), #cond, __FILE__, __LINE__)

void test_config();
void test_tiles();
void test_check();
void test_trace();
void test_invariants();
void test_simulator();
