// The cost of one memory access as a function of the working-set size, for three access patterns.
//
// All three read the same array of 64-byte nodes, one node per access:
//   sequential: node i, then node i + 1
//   random:     a node whose index is computed, so the next address is known before the load ends
//   chase:      a node whose index is stored in the previous node, so the loads form a chain

#include "ring.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>

constexpr std::size_t accesses = std::size_t{1} << 22;

// A cheap hash of the loop counter mapped to [0, count): an index that depends on no load.
inline std::size_t scattered(std::size_t i, std::size_t count)
{
  std::uint64_t h = (i + 1) * 0x9E3779B97F4A7C15u;
  h ^= h >> 32;
  h *= 0xD6E8FEB86659FD93u;
  return static_cast<std::size_t>((static_cast<unsigned __int128>(h) * count) >> 64);
}

void report(benchmark::State& state)
{
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(accesses));
}

void sequential(benchmark::State& state)
{
  const auto ring = sequential_ring(nodes_in(static_cast<std::size_t>(state.range(0))));
  const std::size_t count = ring.size();
  for (auto _ : state) {
    std::uint64_t sum = 0;
    std::size_t at = 0;
    for (std::size_t i = 0; i < accesses; ++i) {
      sum += ring[at].payload;
      if (++at == count) at = 0;
    }
    benchmark::DoNotOptimize(sum);
  }
  report(state);
}

void random_access(benchmark::State& state)
{
  const auto ring = sequential_ring(nodes_in(static_cast<std::size_t>(state.range(0))));
  const std::size_t count = ring.size();
  for (auto _ : state) {
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < accesses; ++i) {
      sum += ring[scattered(i, count)].payload;
    }
    benchmark::DoNotOptimize(sum);
  }
  report(state);
}

void chase(benchmark::State& state)
{
  const auto ring = random_ring(nodes_in(static_cast<std::size_t>(state.range(0))));
  for (auto _ : state) {
    std::uint64_t at = 0;
    for (std::size_t i = 0; i < accesses; ++i) {
      at = ring[at].next;
    }
    benchmark::DoNotOptimize(at);
  }
  report(state);
}

// Working-set sizes in KiB: 4 KiB to 1 GiB, three points per doubling around the cache sizes.
void sizes(benchmark::internal::Benchmark* b)
{
  for (std::int64_t kib = 4; kib <= 1024 * 1024; kib *= 2) {
    b->Arg(kib);
    if (kib >= 16 && kib < 1024 * 1024) b->Arg(kib + kib / 2);
  }
  b->ArgName("KiB")->Unit(benchmark::kMillisecond);
}
BENCHMARK(sequential)->Apply(sizes);
BENCHMARK(random_access)->Apply(sizes);
BENCHMARK(chase)->Apply(sizes);
