#pragma once

#include <chrono>
#include <cstdio>
#include <print>
#include <string_view>

// Reports how long the scope it lives in took, on stderr, when the scope ends.
class scoped_timer {
  std::string_view name_;
  std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
public:
  explicit scoped_timer(std::string_view name) : name_{name} {}
  scoped_timer(const scoped_timer&) = delete;
  scoped_timer& operator=(const scoped_timer&) = delete;
  ~scoped_timer()
  {
    const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start_;
    std::println(stderr, "{:<20} {:>10.3f} ms", name_, elapsed.count());
  }
};
