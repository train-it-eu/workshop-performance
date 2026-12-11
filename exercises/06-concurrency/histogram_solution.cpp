// Exercise: A histogram that does not scale
// Solution
//
// The histograms of two threads are 32 bytes each and sit next to each other in the vector:
// two of them share every cache line, so every increment takes the line away from a neighbour.
//   fix 1: give every thread's histogram its own cache line
//   fix 2: count in a local histogram and write the shared one once
//
//   taskset -c 6-9 ./histogram_solution
#include "harness.h"

#include <array>
#include <new>
#include <print>
#include <random>
#include <span>

using Sample = std::uint16_t;
using Histogram = std::array<std::uint32_t, 8>;

constexpr std::size_t bin_of(Sample sample) { return sample >> 13; }

// The starter's version, kept for comparison.
Histogram histogram_adjacent(std::span<const Sample> samples, int threads)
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

// Fix 1: one cache line per thread.
struct alignas(std::hardware_destructive_interference_size) PaddedHistogram {
  Histogram bins{};
};

Histogram histogram_padded(std::span<const Sample> samples, int threads)
{
  std::vector<PaddedHistogram> per_thread(static_cast<std::size_t>(threads));
  const auto chunk = samples.size() / static_cast<std::size_t>(threads);
  {
    std::vector<std::jthread> workers;
    for (int t = 0; t < threads; ++t)
      workers.emplace_back([&, t] {
        bench::pin_to(t);
        Histogram& mine = per_thread[static_cast<std::size_t>(t)].bins;
        for (const Sample sample : samples.subspan(chunk * static_cast<std::size_t>(t), chunk)) ++mine[bin_of(sample)];
      });
  }
  Histogram total{};
  for (const PaddedHistogram& h : per_thread)
    for (std::size_t bin = 0; bin < total.size(); ++bin) total[bin] += h.bins[bin];
  return total;
}

// Fix 2: count on the thread's own stack, publish once.
Histogram histogram_local(std::span<const Sample> samples, int threads)
{
  std::vector<Histogram> per_thread(static_cast<std::size_t>(threads));
  const auto chunk = samples.size() / static_cast<std::size_t>(threads);
  {
    std::vector<std::jthread> workers;
    for (int t = 0; t < threads; ++t)
      workers.emplace_back([&, t] {
        bench::pin_to(t);
        Histogram local{};
        for (const Sample sample : samples.subspan(chunk * static_cast<std::size_t>(t), chunk)) ++local[bin_of(sample)];
        per_thread[static_cast<std::size_t>(t)] = local;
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
  std::println("{:>7} | {:>10} | {:>10} | {:>10}", "threads", "adjacent", "padded", "local");
  for (int threads = 1; threads <= max_threads; ++threads) {
    const auto ms = [&](auto function) {
      return 1e3 * bench::best_of(5, [&] {
        const auto start = std::chrono::steady_clock::now();
        const Histogram result = function(samples, threads);
        const auto time = std::chrono::steady_clock::now() - start;
        if (result[0] == 0) std::println("EMPTY BIN");
        return std::chrono::duration<double>(time).count();
      });
    };
    std::println("{:7} | {:7.1f} ms | {:7.1f} ms | {:7.1f} ms", threads, ms(histogram_adjacent), ms(histogram_padded),
                 ms(histogram_local));
  }
}
