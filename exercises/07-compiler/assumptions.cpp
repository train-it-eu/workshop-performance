// Exercise: Which assumptions earn their place?
//
// Four functions of an audio pipeline state their preconditions with [[assume]], because
// "it helps the optimizer". An assumption that does not hold is undefined behavior, in
// every build, with no diagnostic.
//
// Decide from measurements which of the four assumptions are worth that risk on the
// compiler you ship with, and replace the others with something that cannot hurt.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <vector>

// Clamps every sample to [-1, 1]. Buffers always hold a whole number of 32-sample blocks.
[[gnu::noinline]] void limit(float* samples, std::size_t count)
{
  [[assume(count > 0 && count % 32 == 0)]];
  for (std::size_t i = 0; i < count; ++i) samples[i] = std::clamp(samples[i], -1.0f, 1.0f);
}

// Converts a power spectrum to magnitudes. Power is never negative.
[[gnu::noinline]] void magnitudes(float* __restrict__ out, const float* power,
                                  std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) {
    [[assume(power[i] >= 0)]];
    out[i] = std::sqrt(power[i]);
  }
}

// The position in a ring buffer. Its capacity is always a power of two.
[[gnu::noinline]] unsigned ring_position(unsigned index, unsigned capacity)
{
  [[assume(capacity != 0 && (capacity & (capacity - 1)) == 0)]];
  return index % capacity;
}

// The share of clipped samples, in percent.
[[gnu::noinline]] int clipped_percent(int clipped, int total)
{
  [[assume(clipped >= 0 && total > 0)]];
  return clipped * 100 / total;
}

// --- the benchmarks
void limit_block(benchmark::State& state)
{
  std::vector<float> samples(static_cast<std::size_t>(state.range(0)), 0.5f);
  for (auto _ : state) {
    limit(samples.data(), samples.size());
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(limit_block)->Arg(32)->Arg(4096);

void magnitudes_of_spectrum(benchmark::State& state)
{
  std::vector<float> power(1024, 2.0f), out(1024);
  for (auto _ : state) {
    benchmark::DoNotOptimize(power.data());
    magnitudes(out.data(), power.data(), power.size());
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(magnitudes_of_spectrum);

void ring_positions(benchmark::State& state)
{
  unsigned capacity = 1024;
  unsigned index = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(capacity);
    index = ring_position(index + 7, capacity);
    benchmark::DoNotOptimize(index);
  }
}
BENCHMARK(ring_positions);

void clipped_share(benchmark::State& state)
{
  int clipped = 37, total = 4096;
  for (auto _ : state) {
    benchmark::DoNotOptimize(clipped);
    benchmark::DoNotOptimize(total);
    benchmark::DoNotOptimize(clipped_percent(clipped, total));
  }
}
BENCHMARK(clipped_share);
