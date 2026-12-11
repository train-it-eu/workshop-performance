// Exercise: Which assumptions earn their place?
// Solution
//
// Every function is here twice, with and without its assumption, so that one run shows
// what each assumption buys. Measured with gcc 15 and clang 22 at -O2:
//   limit            nothing: the loop loses its remainder handling, which is code
//                    that never ran anyway
//   magnitudes       clang vectorizes the loop (4 times faster), gcc does not. The flag
//                    -fno-math-errno gives BOTH compilers the fast loop, with no
//                    undefined behavior (see strict:: and relaxed:: in vectorize.cpp)
//   ring_position    clang replaces the division with a mask, gcc does not. Writing the
//                    mask is as fast on both, and says what is meant
//   clipped_percent  nothing: dividing by a variable is not helped by knowing the signs
// So none of the four has to stay: the preconditions become assertions, one function
// says directly what it wants, and one loop is fixed by a build flag.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <vector>

// --- what stays: the preconditions as assertions, checked in a debug build
// Clamps every sample to [-1, 1]. Buffers always hold a whole number of 32-sample blocks.
[[gnu::noinline]] void limit(float* samples, std::size_t count)
{
  assert(count > 0 && count % 32 == 0);
  for (std::size_t i = 0; i < count; ++i) samples[i] = std::clamp(samples[i], -1.0f, 1.0f);
}

// Converts a power spectrum to magnitudes. Power is never negative.
[[gnu::noinline]] void magnitudes(float* __restrict__ out, const float* power,
                                  std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) out[i] = std::sqrt(power[i]);
}

// The position in a ring buffer. Its capacity is always a power of two.
[[gnu::noinline]] unsigned ring_position(unsigned index, unsigned capacity)
{
  assert(std::has_single_bit(capacity));
  return index & (capacity - 1);
}

// The share of clipped samples, in percent.
[[gnu::noinline]] int clipped_percent(int clipped, int total)
{
  assert(clipped >= 0 && total > 0);
  return clipped * 100 / total;
}

// --- the starter's versions, kept to measure against
[[gnu::noinline]] void limit_assumed(float* samples, std::size_t count)
{
  [[assume(count > 0 && count % 32 == 0)]];
  for (std::size_t i = 0; i < count; ++i) samples[i] = std::clamp(samples[i], -1.0f, 1.0f);
}

[[gnu::noinline]] void magnitudes_assumed(float* __restrict__ out, const float* power,
                                          std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) {
    [[assume(power[i] >= 0)]];
    out[i] = std::sqrt(power[i]);
  }
}

[[gnu::noinline]] unsigned ring_position_modulo(unsigned index, unsigned capacity)
{
  return index % capacity;
}

[[gnu::noinline]] unsigned ring_position_assumed(unsigned index, unsigned capacity)
{
  [[assume(capacity != 0 && (capacity & (capacity - 1)) == 0)]];
  return index % capacity;
}

[[gnu::noinline]] int clipped_percent_assumed(int clipped, int total)
{
  [[assume(clipped >= 0 && total > 0)]];
  return clipped * 100 / total;
}

// --- the benchmarks
template<auto Limit>
void limit_block(benchmark::State& state)
{
  std::vector<float> samples(static_cast<std::size_t>(state.range(0)), 0.5f);
  for (auto _ : state) {
    Limit(samples.data(), samples.size());
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(limit_block<limit>)->Arg(32)->Arg(4096);
BENCHMARK(limit_block<limit_assumed>)->Arg(32)->Arg(4096);

template<auto Magnitudes>
void magnitudes_of_spectrum(benchmark::State& state)
{
  std::vector<float> power(1024, 2.0f), out(1024);
  for (auto _ : state) {
    benchmark::DoNotOptimize(power.data());
    Magnitudes(out.data(), power.data(), power.size());
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(magnitudes_of_spectrum<magnitudes>);
BENCHMARK(magnitudes_of_spectrum<magnitudes_assumed>);

template<auto Position>
void ring_positions(benchmark::State& state)
{
  unsigned capacity = 1024;
  unsigned index = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(capacity);
    index = Position(index + 7, capacity);
    benchmark::DoNotOptimize(index);
  }
}
BENCHMARK(ring_positions<ring_position>);
BENCHMARK(ring_positions<ring_position_modulo>);
BENCHMARK(ring_positions<ring_position_assumed>);

template<auto Percent>
void clipped_share(benchmark::State& state)
{
  int clipped = 37, total = 4096;
  for (auto _ : state) {
    benchmark::DoNotOptimize(clipped);
    benchmark::DoNotOptimize(total);
    benchmark::DoNotOptimize(Percent(clipped, total));
  }
}
BENCHMARK(clipped_share<clipped_percent>);
BENCHMARK(clipped_share<clipped_percent_assumed>);
