// Tooling for the "statistics that slow everybody down" exercise: the workers and the table.
#pragma once

#include "harness.h"

#include <print>

struct Totals {
  std::uint64_t frames, bytes, largest;
};

// A telemetry frame: a few bytes of header work and a payload size.
inline std::uint32_t process_frame(std::uint64_t& state)
{
  for (int i = 0; i < 16; ++i) state = bench::xorshift(state);  // "decoding": private work
  return 64 + static_cast<std::uint32_t>(state % 1400);        // the size of the decoded frame
}

// Statistics is any type with record(thread, size) and totals().
template<typename Statistics>
int measure_frame_stats()
{
  constexpr std::uint64_t frames_per_thread = 5'000'000;
  const int max_threads = static_cast<int>(bench::allowed_cpus().size());
  std::println("{:>7} | {:>16} | {:>8}", "threads", "frames per second", "scaling");
  double one_thread = 0;
  for (int threads = 1; threads <= max_threads; ++threads) {
    Totals totals{};
    const double seconds = bench::best_of(5, [&] {
      Statistics statistics(threads);
      const auto time = bench::run_threads(threads, [&](int t) {
        std::uint64_t state = static_cast<std::uint64_t>(t) + 1;
        for (std::uint64_t i = 0; i < frames_per_thread; ++i) statistics.record(t, process_frame(state));
      });
      totals = statistics.totals();
      return time.count();
    });
    const double rate = static_cast<double>(frames_per_thread) * threads / seconds;
    if (threads == 1) one_thread = rate;
    std::println("{:7} | {:14.1f} M | {:7.2f}x   ({} frames, {} bytes, largest {})", threads, rate / 1e6,
                 rate / one_thread, totals.frames, totals.bytes, totals.largest);
  }
  return 0;
}
