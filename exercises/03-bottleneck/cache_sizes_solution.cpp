// Exercise: Find the cache sizes of this machine
// Solution
//
// Solution: the ring was linked in address order, so the hardware prefetcher had every node in the
// cache before the walk got to it. Linked in a random order, each step has to wait for its load,
// and the time per step is the latency of the cache level the working set still fits in.

#include "ring.h"
#include <benchmark/benchmark.h>
#include <cstdint>

constexpr std::size_t steps = std::size_t{1} << 21;

void walk(benchmark::State& state)
{
  const auto ring = random_ring(nodes_in(static_cast<std::size_t>(state.range(0))));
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
