// Exercise: A filter the branch predictor cannot learn
//
// A quality gate keeps the samples that are at or above a threshold, in their original order.
//
// Measure it for input in random order and for the same input sorted. Then make the random
// case as fast as the sorted one, without sorting anything. When that works: find an input
// for which your version is slower than this one.
//
// Solution

#include <benchmark/benchmark.h>
#include <algorithm>
#include <random>
#include <span>
#include <vector>

// Copies the samples >= threshold to `out` (which has room for all of them); returns how many.
[[gnu::noinline]] std::size_t keep(std::span<const int> in, int threshold, int* out)
{
  std::size_t kept = 0;
  for (const int sample : in) {
    if (sample >= threshold) out[kept++] = sample;
  }
  return kept;
}

// Every sample is written; the comparison only decides whether the next one overwrites it.
[[gnu::noinline]] std::size_t keep_branchless(std::span<const int> in, int threshold, int* out)
{
  std::size_t kept = 0;
  for (const int sample : in) {
    out[kept] = sample;
    kept += (sample >= threshold);
  }
  return kept;
}

// --- the measurement --------------------------------------------------------------------

namespace {

constexpr std::size_t count = 256 * 1024;

// Samples from 0 to 99, uniformly distributed: a threshold of 100 - p keeps p percent of them.
std::vector<int> make_samples()
{
  std::vector<int> samples(count);
  std::mt19937 gen(42);
  std::uniform_int_distribution<int> dist(0, 99);
  for (auto& s : samples) s = dist(gen);
  return samples;
}

template<auto Keep>
void measure(benchmark::State& state, const std::vector<int>& samples, int percent_kept)
{
  std::vector<int> out(count + 1);
  for (auto _ : state) {
    auto kept = Keep(samples, 100 - percent_kept, out.data());
    benchmark::DoNotOptimize(kept);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}

template<auto Keep>
void random_order(benchmark::State& state)
{
  measure<Keep>(state, make_samples(), static_cast<int>(state.range(0)));
}

template<auto Keep>
void sorted(benchmark::State& state)
{
  auto samples = make_samples();
  std::ranges::sort(samples);
  measure<Keep>(state, samples, static_cast<int>(state.range(0)));
}

// The answer to "find an input": sweep the share of samples that pass.
#define SWEEP ArgName("percent_kept")->Arg(0)->Arg(1)->Arg(5)->DenseRange(10, 90, 10)->Arg(95)->Arg(99)->Arg(100)

BENCHMARK(random_order<keep>)->Name("branch/random_order")->SWEEP;
BENCHMARK(random_order<keep_branchless>)->Name("branchless/random_order")->SWEEP;
BENCHMARK(sorted<keep>)->Name("branch/sorted")->ArgName("percent_kept")->Arg(50);
BENCHMARK(sorted<keep_branchless>)->Name("branchless/sorted")->ArgName("percent_kept")->Arg(50);

}  // namespace
