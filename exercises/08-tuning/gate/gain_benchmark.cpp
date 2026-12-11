// The same three functions under Google Benchmark, for a baseline file and tools/compare.py:
//
//   gain_benchmark --benchmark_filter=baseline   --benchmark_repetitions=10 --benchmark_out=before.json
//   gain_benchmark --benchmark_filter=regressed  --benchmark_repetitions=10 --benchmark_out=after.json

#include "gain.h"
#include <cmath>
#include <benchmark/benchmark.h>
#include <vector>

namespace {

template<auto ApplyGain>
void apply_gain(benchmark::State& state)
{
  std::vector<float> buffer(4096);
  for (std::size_t i = 0; i < buffer.size(); ++i) buffer[i] = std::sin(0.01f * static_cast<float>(i));
  for (auto _ : state) {
    ApplyGain(buffer, 1.5f);
    benchmark::DoNotOptimize(buffer.data());
    benchmark::ClobberMemory();
  }
}

[[gnu::noinline]] void baseline(std::span<float> s, float gain) { apply_gain_baseline(s, gain); }
[[gnu::noinline]] void refactored(std::span<float> s, float gain) { apply_gain_refactored(s, gain); }
[[gnu::noinline]] void regressed(std::span<float> s, float gain) { apply_gain_regressed(s, gain); }

}  // namespace

BENCHMARK(apply_gain<baseline>)->Name("apply_gain/baseline");
BENCHMARK(apply_gain<refactored>)->Name("apply_gain/refactored");
BENCHMARK(apply_gain<regressed>)->Name("apply_gain/regressed");
