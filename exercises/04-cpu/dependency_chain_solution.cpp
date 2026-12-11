// Exercise: Break the dependency chain
//
// A receiver correlates every incoming block of samples with a reference signal.
// The block and the reference fit in the L1 cache, there is no branch to mispredict and
// nothing is allocated: the profile shows one hot loop and nothing to remove from it.
//
// Make correlate() at least three times faster without changing a compiler flag.
// Then compare the result of your version with the original, digit by digit, and explain it.
//
// Solution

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

// Four sums that do not wait for each other. The additions happen in a different order, so
// the result differs in its last digits: neither of the two is "the" right answer.
[[gnu::noinline]] float correlate_4(std::span<const float> block, std::span<const float> reference)
{
  float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
  std::size_t i = 0;
  for (; i + 4 <= block.size(); i += 4) {
    s0 += block[i] * reference[i];
    s1 += block[i + 1] * reference[i + 1];
    s2 += block[i + 2] * reference[i + 2];
    s3 += block[i + 3] * reference[i + 3];
  }
  for (; i < block.size(); ++i) s0 += block[i] * reference[i];
  return (s0 + s1) + (s2 + s3);
}

[[gnu::noinline]] float correlate_8(std::span<const float> block, std::span<const float> reference)
{
  float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f, s5 = 0.0f, s6 = 0.0f, s7 = 0.0f;
  std::size_t i = 0;
  for (; i + 8 <= block.size(); i += 8) {
    s0 += block[i] * reference[i];
    s1 += block[i + 1] * reference[i + 1];
    s2 += block[i + 2] * reference[i + 2];
    s3 += block[i + 3] * reference[i + 3];
    s4 += block[i + 4] * reference[i + 4];
    s5 += block[i + 5] * reference[i + 5];
    s6 += block[i + 6] * reference[i + 6];
    s7 += block[i + 7] * reference[i + 7];
  }
  for (; i < block.size(); ++i) s0 += block[i] * reference[i];
  return ((s0 + s1) + (s2 + s3)) + ((s4 + s5) + (s6 + s7));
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

template<auto Correlate>
void correlation(benchmark::State& state)
{
  const auto block = make_signal(1);
  const auto reference = make_signal(2);
  for (auto _ : state) {
    auto result = Correlate(block, reference);
    benchmark::DoNotOptimize(result);
  }
  state.SetItemsProcessed(state.iterations() * count);
  state.SetLabel(std::format("result = {:.9g}", Correlate(block, reference)));
}
BENCHMARK(correlation<correlate>);
BENCHMARK(correlation<correlate_4>);
BENCHMARK(correlation<correlate_8>);

}  // namespace
