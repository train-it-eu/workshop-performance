// Tooling for the "hand-off between two threads" exercise: the two threads and the tables.
#pragma once

#include "harness.h"

#include <print>

struct Frame {
  std::uint64_t sent_at;  // TSC at the moment of sending
  std::uint64_t sequence;
  float samples[6];
};

// Channel is any type constructible from a capacity, with
//   bool try_push(const Frame&)   called by the producer thread only
//   bool try_pop(Frame&)          called by the consumer thread only
template<typename Channel>
int measure_handoff()
{
  // 1. As fast as both sides can go.
  constexpr std::uint64_t frames = 4'000'000;
  const double rate = -bench::best_of(5, [] {
    Channel channel(4096);
    std::uint64_t sum = 0;
    const auto time = bench::run_threads(2, [&](int t) {
      Frame frame{};
      if (t == 0)
        for (std::uint64_t i = 0; i < frames; ++i) {
          frame.sequence = i;
          while (!channel.try_push(frame)) _mm_pause();
        }
      else
        for (std::uint64_t i = 0; i < frames; ++i) {
          while (!channel.try_pop(frame)) _mm_pause();
          sum += frame.sequence;
        }
    });
    if (sum != frames * (frames - 1) / 2) std::println("FRAMES LOST OR DUPLICATED");
    return -(frames / time.count());
  });
  std::println("throughput: {:.1f} million frames per second", rate / 1e6);

  // 2. One frame every 5 microseconds: how old is a frame when the consumer gets it?
  constexpr int paced_frames = 100'000;
  struct Latency {
    double p50, p99, p999, max;
  } best{0, 0, 1e18, 0};
  for (int run = 0; run < 5; ++run) {
    Channel channel(4096);
    std::vector<std::uint64_t> ticks;
    ticks.reserve(paced_frames);
    const auto gap = static_cast<std::uint64_t>(5'000 * bench::tsc_ticks_per_ns());
    bench::run_threads(2, [&](int t) {
      Frame frame{};
      if (t == 0) {
        auto next = __rdtsc() + gap;
        for (int i = 0; i < paced_frames; ++i) {
          while (__rdtsc() < next) _mm_pause();
          next += gap;
          frame.sent_at = __rdtsc();
          while (!channel.try_push(frame)) _mm_pause();
        }
      }
      else
        for (int i = 0; i < paced_frames; ++i) {
          while (!channel.try_pop(frame)) {}
          ticks.push_back(__rdtsc() - frame.sent_at);
        }
    });
    const auto ns = [&](double q) { return static_cast<double>(bench::quantile(ticks, q)) / bench::tsc_ticks_per_ns(); };
    if (const Latency l{ns(0.5), ns(0.99), ns(0.999), ns(1.0)}; l.p999 < best.p999) best = l;
  }
  std::println("latency:    median {:.0f} ns, 99% {:.0f} ns, 99.9% {:.0f} ns, max {:.0f} ns", best.p50, best.p99,
               best.p999, best.max);
  return 0;
}
