// Exercise: Find the cache sizes of this machine
//
// The benchmark walks a ring of nodes, one cache line per node, for working sets from 4 KiB to
// 256 MiB. Its author expected the time per step to show where each cache level ends.
// The curve is flat. Make the benchmark reveal the caches, read the size of each level from its
// output, and compare them with what `lscpu --caches` says.

#include "ring.h"
#include <benchmark/benchmark.h>
#include <cstdint>

constexpr std::size_t steps = std::size_t{1} << 21;

void walk(benchmark::State& state)
{
  const auto ring = sequential_ring(nodes_in(static_cast<std::size_t>(state.range(0))));
  for (auto _ : state) {
    std::uint64_t at = 0;
    for (std::size_t i = 0; i < steps; ++i) {
      at = ring[at].next;
    }
    benchmark::DoNotOptimize(at);
  }
  state.counters["ns_per_step"] =
    benchmark::Counter(static_cast<double>(steps), benchmark::Counter::kIsIterationInvariantRate |
                                                     benchmark::Counter::kInvert);
}
BENCHMARK(walk)->ArgName("KiB")->RangeMultiplier(2)->Range(4, 256 * 1024)->Unit(benchmark::kMillisecond);
