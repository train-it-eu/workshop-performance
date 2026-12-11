// The same container, the same elements, the same loop: a list that was just built,
// and a list whose nodes are no longer in the order in which the allocator handed them out.

#include <benchmark/benchmark.h>
#include <cstdint>
#include <list>
#include <numeric>
#include <random>
#include <vector>

struct reading {
  std::uint64_t sensor;
  std::uint64_t value;
};

std::list<reading> build(std::size_t size)
{
  std::mt19937_64 gen{2026};
  std::list<reading> readings;
  for (std::size_t i = 0; i < size; ++i) readings.push_back({.sensor = gen(), .value = i});
  return readings;
}

std::uint64_t total(const auto& readings)
{
  return std::accumulate(readings.begin(), readings.end(), std::uint64_t{0},
                         [](std::uint64_t sum, const reading& r) { return sum + r.value; });
}

// Built in the benchmark: consecutive nodes sit next to each other in memory.
void list_just_built(benchmark::State& state)
{
  const auto readings = build(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    benchmark::DoNotOptimize(readings.begin());
    benchmark::DoNotOptimize(total(readings));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(list_just_built)->RangeMultiplier(32)->Range(1 << 10, 1 << 20);

// The same nodes relinked in another order, as hours of insertions and removals leave them.
void list_in_use(benchmark::State& state)
{
  auto readings = build(static_cast<std::size_t>(state.range(0)));
  readings.sort([](const reading& lhs, const reading& rhs) { return lhs.sensor < rhs.sensor; });
  for (auto _ : state) {
    benchmark::DoNotOptimize(readings.begin());
    benchmark::DoNotOptimize(total(readings));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(list_in_use)->RangeMultiplier(32)->Range(1 << 10, 1 << 20);

void vector(benchmark::State& state)
{
  const auto list = build(static_cast<std::size_t>(state.range(0)));
  const std::vector<reading> readings(list.begin(), list.end());
  for (auto _ : state) {
    benchmark::DoNotOptimize(readings.data());
    benchmark::DoNotOptimize(total(readings));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(vector)->RangeMultiplier(32)->Range(1 << 10, 1 << 20);
