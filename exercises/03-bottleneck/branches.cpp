// What does a mispredicted branch cost, and when does the compiler make the question go away?
//
// The same samples are processed in their arrival order (random) and sorted. The work is identical:
// only the order, and so the predictability of the comparison, changes.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

struct sample {
  std::uint16_t channel;  // 0..15
  std::uint16_t value;    // 0..999
};

std::vector<sample> make_samples(std::size_t count, bool sorted)
{
  std::vector<sample> samples(count);
  std::mt19937 gen{42};
  std::uniform_int_distribution<int> channel{0, 15}, value{0, 999};
  for (auto& s : samples) {
    s.channel = static_cast<std::uint16_t>(channel(gen));
    s.value = static_cast<std::uint16_t>(value(gen));
  }
  if (sorted) std::ranges::sort(samples, {}, &sample::value);
  return samples;
}

// The body of the `if` is a single addition: compilers turn it into a conditional move or a vector blend.
std::uint64_t sum_above(std::span<const sample> samples, std::uint16_t limit)
{
  std::uint64_t sum = 0;
  for (const sample& s : samples) {
    if (s.value >= limit) sum += s.value;
  }
  return sum;
}

using alarm_counters = std::array<std::uint32_t, 16>;

// The body of the `if` writes to memory: the compiler must not invent a store, so the branch stays.
void count_alarms(std::span<const sample> samples, std::uint16_t limit,
                  alarm_counters& alarms)
{
  for (const sample& s : samples) {
    if (s.value >= limit) ++alarms[s.channel];
  }
}

// The same result with no branch: the condition becomes a number that is added.
void count_alarms_branchless(std::span<const sample> samples, std::uint16_t limit,
                             alarm_counters& alarms)
{
  for (const sample& s : samples) {
    alarms[s.channel] += (s.value >= limit);
  }
}

constexpr std::size_t count = 256 * 1024;  // 1 MiB of samples

void sum_above_limit(benchmark::State& state)
{
  const auto samples = make_samples(count, state.range(0) != 0);
  const auto limit = static_cast<std::uint16_t>(state.range(1));
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(sum_above(samples, limit));
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(count));
}
BENCHMARK(sum_above_limit)->ArgNames({"sorted", "limit"})->Args({0, 500})->Args({1, 500});

template<auto Count>
void alarms_per_channel(benchmark::State& state)
{
  const auto samples = make_samples(count, state.range(0) != 0);
  const auto limit = static_cast<std::uint16_t>(state.range(1));
  alarm_counters alarms{};
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    Count(samples, limit, alarms);
    benchmark::DoNotOptimize(alarms.data());
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(count));
}
// The alarm fires for values >= limit: 0 = always, 500 = half of the samples, 1000 = never.
void limits(benchmark::internal::Benchmark* b)
{
  b->ArgNames({"sorted", "limit"});
  for (const int limit : {0, 10, 50, 100, 250, 500, 750, 900, 950, 990, 1000}) b->Args({0, limit});
  for (const int limit : {100, 500, 900}) b->Args({1, limit});
}
BENCHMARK(alarms_per_channel<count_alarms>)->Apply(limits);
BENCHMARK(alarms_per_channel<count_alarms_branchless>)
  ->ArgNames({"sorted", "limit"})
  ->Args({0, 500})->Args({1, 500});
