// Exercise: A histogram that does not scale
//
// 64 million sensor samples are sorted into 8 bins. The work is split over several threads,
// every thread fills a histogram of its own, and the histograms are added up at the end:
// no locks, no atomics, no shared data. It gets slower with every thread.
//
// Make it scale. There are two different fixes: find both, and measure both.
//
//   taskset -c 2-5 ./histogram
#include "harness.h"

#include <array>
#include <print>
#include <random>
#include <span>

using Sample = std::uint16_t;
using Histogram = std::array<std::uint32_t, 8>;

constexpr std::size_t bin_of(Sample sample) { return sample >> 13; }

Histogram histogram(std::span<const Sample> samples, int threads)
{
  std::vector<Histogram> per_thread(static_cast<std::size_t>(threads));
  const auto chunk = samples.size() / static_cast<std::size_t>(threads);
  {
    std::vector<std::jthread> workers;
    for (int t = 0; t < threads; ++t)
      workers.emplace_back([&, t] {
        bench::pin_to(t);
        Histogram& mine = per_thread[static_cast<std::size_t>(t)];
        for (const Sample sample : samples.subspan(chunk * static_cast<std::size_t>(t), chunk)) ++mine[bin_of(sample)];
      });
  }
  Histogram total{};
  for (const Histogram& h : per_thread)
    for (std::size_t bin = 0; bin < total.size(); ++bin) total[bin] += h[bin];
  return total;
}

int main()
{
  std::vector<Sample> samples(std::size_t{1} << 26);
  std::mt19937 generator(42);
  for (Sample& sample : samples) sample = static_cast<Sample>(generator());

  const int max_threads = static_cast<int>(bench::allowed_cpus().size());
  std::println("{:>7} | {:>10} | {:>8}", "threads", "time", "speedup");
  double one_thread = 0;
  for (int threads = 1; threads <= max_threads; ++threads) {
    Histogram result{};
    const double ms = 1e3 * bench::best_of(5, [&] {
      const auto start = std::chrono::steady_clock::now();
      result = histogram(samples, threads);
      return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    });
    if (threads == 1) one_thread = ms;
    std::println("{:7} | {:7.1f} ms | {:7.2f}x   (bin 0: {})", threads, ms, one_thread / ms, result[0]);
  }
}
