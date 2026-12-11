// Exercise: How quiet is this core?
// Solution
//
// The gaps are sorted and reported as percentiles, and counted in buckets a decade wide: the
// count of long gaps says how often the machine interrupts, the maximum says for how long.
//
//   jitter_solution [samples]     e.g.  taskset -c 3 ./jitter_solution

#include "tsc_clock.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <print>
#include <vector>

int main(int argc, char* argv[])
{
  const std::size_t samples = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 20'000'000;
  const double ns_per_tick = nanoseconds_per_tick();

  std::vector<std::uint32_t> gaps(samples);   // zero-filled: every page is touched before the loop
  const std::uint64_t first = ticks();
  std::uint64_t previous = first;
  for (auto& gap : gaps) {
    const std::uint64_t now = ticks();
    gap = static_cast<std::uint32_t>(now - previous);
    previous = now;
  }
  const double total_ms = static_cast<double>(previous - first) * ns_per_tick / 1e6;

  std::ranges::sort(gaps);
  const auto ns = [&](std::size_t rank) { return static_cast<double>(gaps[rank]) * ns_per_tick; };
  const auto percentile = [&](double p) {
    return ns(static_cast<std::size_t>(p / 100.0 * static_cast<double>(samples - 1) + 0.5));
  };

  std::println("{} samples in {:.0f} ms, one tick is {:.4f} ns", samples, total_ms, ns_per_tick);
  std::println("min {:.1f} ns, p50 {:.1f} ns, p99 {:.1f} ns, p99.9 {:.1f} ns, p99.99 {:.1f} ns, max {:.0f} ns",
               ns(0), percentile(50), percentile(99), percentile(99.9), percentile(99.99), ns(samples - 1));

  // Buckets a decade wide: below 100 ns, 100 ns to 1 us, ... , 1 ms and above.
  constexpr std::array<const char*, 6> labels{"< 100 ns", "100 ns - 1 us", "1 - 10 us",
                                              "10 - 100 us", "100 us - 1 ms", ">= 1 ms"};
  std::array<std::size_t, 6> counts{};
  std::array<double, 6> time_ns{};
  for (const std::uint32_t gap : gaps) {
    const double gap_ns = static_cast<double>(gap) * ns_per_tick;
    std::size_t bucket = 0;
    for (double limit = 100.0; bucket < 5 && gap_ns >= limit; limit *= 10.0) ++bucket;
    ++counts[bucket];
    time_ns[bucket] += gap_ns;
  }
  for (std::size_t i = 0; i < labels.size(); ++i)
    std::println("{:>14}: {:>10} gaps, {:8.3f} ms in total", labels[i], counts[i], time_ns[i] / 1e6);
}
