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

// For timing one short call. A bare rdtsc may run before the work ahead of it has finished, so a
// cache miss still in flight (a dummy message's, say) is charged to the call being timed: on
// 2026-12-14 that made warm_up's warmed call look 3 times slower than a cold one. The fences keep
// exactly the call between the two reads, at a cost of a few ns per read.
inline std::uint64_t ticks_fenced()
{
  _mm_lfence();
  const std::uint64_t t = __rdtsc();
  _mm_lfence();
  return t;
}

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
