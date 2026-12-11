// Memory-level parallelism: how many cache misses can one core wait for at the same time?
//
// `Lanes` independent traversals walk the same ring, which is far larger than the last-level cache.
// Every step of every lane is a cache miss. A lane waits for its own miss, but not for the others.

#include "ring.h"
#include <benchmark/benchmark.h>
#include <array>
#include <cstdint>

constexpr std::size_t working_set_kib = 512 * 1024;  // 512 MiB
constexpr std::size_t steps = std::size_t{1} << 20;

const ring_nodes& big_ring()
{
  static const auto ring = random_ring(nodes_in(working_set_kib));
  return ring;
}

template<std::size_t Lanes>
void chase_lanes(benchmark::State& state)
{
  const auto& ring = big_ring();          // 512 MiB: every step is a cache miss
  std::array<std::uint64_t, Lanes> at;    // where each lane is: they start far apart
  for (std::size_t lane = 0; lane < Lanes; ++lane) at[lane] = lane * (ring.size() / Lanes);
  for (auto _ : state) {
    for (std::size_t i = 0; i < steps; ++i) {
      for (std::size_t lane = 0; lane < Lanes; ++lane) at[lane] = ring[at[lane]].next;
    }
    benchmark::DoNotOptimize(at);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(steps * Lanes));
}
BENCHMARK(chase_lanes<1>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<2>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<3>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<4>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<6>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<8>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<10>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<12>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<16>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<20>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<24>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<32>)->Unit(benchmark::kMillisecond);
BENCHMARK(chase_lanes<48>)->Unit(benchmark::kMillisecond);
