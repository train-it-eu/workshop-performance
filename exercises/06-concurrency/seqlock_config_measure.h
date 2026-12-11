// Tooling for the "configuration read by a hot thread" exercise.
#pragma once

#include "harness.h"

#include <print>

struct Config {
  double gain, offset, low, high;
  std::uint64_t version;  // the updater keeps: gain == offset == low == high == version
};

// Shared is any type with store(const Config&) for the one updater and load() for the hot thread.
template<typename Shared>
int measure_config(std::chrono::milliseconds duration = std::chrono::milliseconds(1000))
{
  Shared shared;
  std::atomic<bool> stop = false;
  std::uint64_t reads = 0, inconsistent = 0, updates = 0;
  const auto time = bench::run_threads(2, [&](int t) {
    if (t == 0) {  // the hot thread
      const auto until = std::chrono::steady_clock::now() + duration;
      double applied = 0;
      while (std::chrono::steady_clock::now() < until)
        for (int i = 0; i < 1000; ++i) {
          const Config config = shared.load();
          if (config.gain != static_cast<double>(config.version) || config.gain != config.high) ++inconsistent;
          applied += config.gain * 0.5 + config.offset;
          ++reads;
        }
      stop.store(true, std::memory_order_release);
      if (applied < 0) std::println("?");
    }
    else  // the updater: a new configuration every 20 microseconds
      for (std::uint64_t v = 1; !stop.load(std::memory_order_acquire); ++v) {
        const auto d = static_cast<double>(v);
        shared.store({d, d, d, d, v});
        ++updates;
        for (int i = 0; i < 400; ++i) _mm_pause();
      }
  });
  std::println("{:.1f} million reads per second, {:.1f} ns per read, {} updates, {} inconsistent reads",
               static_cast<double>(reads) / time.count() / 1e6, time.count() / static_cast<double>(reads) * 1e9, updates,
               inconsistent);
  return inconsistent != 0;
}
