// The same function measured twice: as a stream of independent calls, and as a chain in
// which every call needs the result of the one before it.

#include "schedule.h"
#include <benchmark/benchmark.h>
#include <cstdint>
#include <numeric>
#include <random>
#include <vector>

// --- three divisions -----------------------------------------------------------------

void phase_stream(benchmark::State& state)
{
  const schedule s = load_schedule();
  std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    benchmark::DoNotOptimize(timestamp);
    benchmark::DoNotOptimize(phase(timestamp, s));
  }
}
BENCHMARK(phase_stream);

void phase_chain(benchmark::State& state)
{
  const schedule s = load_schedule();
  std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    timestamp += phase(timestamp, s);  // the next call cannot start before this one ends
    benchmark::DoNotOptimize(timestamp);
  }
}
BENCHMARK(phase_chain);

// --- one read from a table -----------------------------------------------------------

// A table in which every entry holds the index of another one, as a single random cycle.
std::vector<std::uint32_t> make_table(std::size_t entries)
{
  std::vector<std::uint32_t> order(entries);
  std::iota(order.begin(), order.end(), 0u);
  std::shuffle(order.begin(), order.end(), std::mt19937{2026});
  std::vector<std::uint32_t> table(entries);
  for (std::size_t i = 0; i < entries; ++i) table[order[i]] = order[(i + 1) % entries];
  return table;
}

void lookup_stream(benchmark::State& state)
{
  const auto table = make_table(static_cast<std::size_t>(state.range(0)));
  const auto keys = make_table(table.size());  // random keys, known in advance
  std::size_t i = 0;
  for (auto _ : state) {
    std::uint32_t value = table[keys[i]];  // the key does not depend on the previous lookup
    benchmark::DoNotOptimize(value);
    if (++i == keys.size()) i = 0;
  }
  state.SetLabel(std::to_string(table.size() * sizeof(std::uint32_t) / 1024) + " KiB");
}
BENCHMARK(lookup_stream)->Arg(1 << 12)->Arg(1 << 24);

void lookup_chain(benchmark::State& state)
{
  const auto table = make_table(static_cast<std::size_t>(state.range(0)));
  std::uint32_t key = 0;
  for (auto _ : state) {
    key = table[key];  // the next key is the result of this lookup
    benchmark::DoNotOptimize(key);
  }
  state.SetLabel(std::to_string(table.size() * sizeof(std::uint32_t) / 1024) + " KiB");
}
BENCHMARK(lookup_chain)->Arg(1 << 12)->Arg(1 << 24);
