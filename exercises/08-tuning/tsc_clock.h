#pragma once

#include <chrono>
#include <cstdint>
#include <x86intrin.h>

// The CPU's time stamp counter as a clock.
//
// It is a clock only on a CPU with an invariant TSC (`constant_tsc` and `nonstop_tsc` in
// /proc/cpuinfo): there it ticks at a fixed rate whatever the core's frequency and sleep state.
// It counts ticks, not nanoseconds, so it is calibrated against the steady clock once.
inline std::uint64_t ticks() { return __rdtsc(); }

inline double nanoseconds_per_tick()
{
  using clock = std::chrono::steady_clock;
  const auto start_time = clock::now();
  const std::uint64_t start_ticks = ticks();
  while (clock::now() - start_time < std::chrono::milliseconds(200)) {
  }
  const std::uint64_t end_ticks = ticks();
  const std::chrono::duration<double, std::nano> elapsed = clock::now() - start_time;
  return elapsed.count() / static_cast<double>(end_ticks - start_ticks);
}
