// Chapter 5: the handler of a rare event finds its data evicted from the cache.
//
// Between two events the program does its usual work, which goes through 64 MiB of other data.
// The handler then reads 16 records of its own. It is timed once per event, either as found
// (cold) or after a warming pass that read the same records just before the event arrived.
//
//   taskset -c 5 ./cache_warming

#include "common.h"
#include <x86intrin.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <print>
#include <vector>

namespace {

struct limits {
  std::uint64_t values[8];
};

constexpr std::size_t records = 16;

[[gnu::noinline]] std::uint64_t handle(const std::vector<limits>& table, const std::vector<std::uint32_t>& which)
{
  std::uint64_t total = 0;
  for (std::size_t i = 0; i < records; ++i) total += table[which[i]].values[0];
  return total;
}

[[gnu::noinline]] std::uint64_t usual_work(const std::vector<std::uint64_t>& other)
{
  std::uint64_t total = 0;
  for (const std::uint64_t x : other) total += x;
  return total;
}

double ns_per_tick()
{
  const auto t0 = std::chrono::steady_clock::now();
  const std::uint64_t c0 = __rdtsc();
  while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(200)) {}
  const std::uint64_t c1 = __rdtsc();
  const auto t1 = std::chrono::steady_clock::now();
  return std::chrono::duration<double, std::nano>(t1 - t0).count() / static_cast<double>(c1 - c0);
}

double median_latency(bool warm)
{
  const std::vector<limits> table(1 << 16, limits{{1, 2, 3, 4, 5, 6, 7, 8}});   // 4 MiB
  const std::vector<std::uint64_t> other(std::size_t{8} << 20, 1);              // 64 MiB
  const auto which = shuffled_indices(table.size());
  volatile std::uint64_t sink = 0;
  std::vector<std::uint64_t> samples(301);
  for (auto& s : samples) {
    sink = sink + usual_work(other);
    if (warm) sink = sink + handle(table, which);   // the warming pass: the result is thrown away
    _mm_lfence();
    const std::uint64_t t0 = __rdtsc();
    sink = sink + handle(table, which);
    _mm_lfence();
    s = __rdtsc() - t0;
  }
  std::ranges::sort(samples);
  return static_cast<double>(samples[samples.size() / 2]) * ns_per_tick();
}

}  // namespace

int main()
{
  std::println("handler, data as found:   {:6.0f} ns", median_latency(false));
  std::println("handler, data kept warm:  {:6.0f} ns", median_latency(true));
}
