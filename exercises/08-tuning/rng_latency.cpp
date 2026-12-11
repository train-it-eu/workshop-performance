// How long does one random number take? Not the average: every single call.
//
// Times each call of a generator with the time stamp counter and prints the percentiles,
// and the cost of the calls that refill the generator's state.
//
//   rng_latency [calls]

#include "tsc_clock.h"
#include <algorithm>
#include <cstdlib>
#include <print>
#include <random>
#include <vector>

namespace {

template<typename Generator>
void measure(const char* name, Generator generator, std::size_t calls, double ns_per_tick, bool print_series)
{
  std::vector<std::uint32_t> ticks_per_call(calls);
  std::uint64_t sum = 0;
  for (auto& t : ticks_per_call) {
    const std::uint64_t start = ticks();
    sum += generator();
    t = static_cast<std::uint32_t>(ticks() - start);
  }
  if (print_series) {   // the raw series of the first calls, for the chart
    for (std::size_t i = 0; i < 2000 && i < calls; ++i)
      std::println("series {} {:.1f}", i, ticks_per_call[i] * ns_per_tick);
  }
  auto sorted = ticks_per_call;
  std::ranges::sort(sorted);
  const auto ns = [&](double p) {
    return sorted[static_cast<std::size_t>(p / 100.0 * static_cast<double>(calls - 1) + 0.5)] * ns_per_tick;
  };
  std::println("{:<22} p50 {:6.1f} ns  p99 {:6.1f} ns  p99.9 {:7.1f} ns  max {:9.1f} ns  (checksum {})", name,
               ns(50), ns(99), ns(99.9), sorted.back() * ns_per_tick, sum % 1000);
}

// xorshift64*: a fixed handful of instructions per call, no state to refill.
struct Xorshift {
  std::uint64_t state = 0x9E3779B97F4A7C15ull;
  std::uint64_t operator()()
  {
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    return state * 0x2545F4914F6CDD1Dull;
  }
};

}  // namespace

int main(int argc, char* argv[])
{
  const std::size_t calls = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 10'000'000;
  const bool series = argc > 2;
  const double ns_per_tick = nanoseconds_per_tick();

  measure("clock only", [] { return 0; }, calls, ns_per_tick, false);
  measure("std::mt19937", std::mt19937{42}, calls, ns_per_tick, series);
  measure("std::mt19937_64", std::mt19937_64{42}, calls, ns_per_tick, false);
  measure("std::minstd_rand", std::minstd_rand{42}, calls, ns_per_tick, false);
  measure("xorshift64*", Xorshift{}, calls, ns_per_tick, false);
  measure("rand()", [] { return std::rand(); }, calls, ns_per_tick, false);
}
