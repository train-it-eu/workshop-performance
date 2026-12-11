// Exercise: Break the dependency chain
//
// A receiver correlates every incoming block of samples with a reference signal.
// The block and the reference fit in the L1 cache, there is no branch to mispredict and
// nothing is allocated: the profile shows one hot loop and nothing to remove from it.
//
// Make correlate() at least three times faster without changing a compiler flag.
// Then compare the result of your version with the original, digit by digit, and explain it.

#include <benchmark/benchmark.h>
#include <format>
#include <random>
#include <span>
#include <vector>

[[gnu::noinline]] float correlate(std::span<const float> block, std::span<const float> reference)
{
  float sum = 0.0f;
  for (std::size_t i = 0; i < block.size(); ++i) sum += block[i] * reference[i];
  return sum;
}

// --- the measurement --------------------------------------------------------------------

namespace {

constexpr std::size_t count = 2048;

std::vector<float> make_signal(unsigned seed)
{
  std::vector<float> signal(count);
  std::mt19937 gen(seed);
  std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
  for (auto& s : signal) s = dist(gen);
  return signal;
}

void correlation(benchmark::State& state)
{
  const auto block = make_signal(1);
  const auto reference = make_signal(2);
  for (auto _ : state) {
    auto result = correlate(block, reference);
    benchmark::DoNotOptimize(result);
  }
  state.SetItemsProcessed(state.iterations() * count);
  state.SetLabel(std::format("result = {:.9g}", correlate(block, reference)));
}
BENCHMARK(correlation);

}  // namespace
