// Five loops the vectorizer gives up on, one for each precondition, and their fixes.
// Built with -O3: gcc uses its full vectorizer cost model only from that level up.
//
// Ask the compiler why:
//   g++-15     -O3 -fopt-info-vec-missed ...
//   clang++-22 -O2 -Rpass=loop-vectorize -Rpass-missed=loop-vectorize
//                  -Rpass-analysis=loop-vectorize ...

#include "../02-measurement/checksum.h"
#include "calibration.h"
#include "fp_kernels.h"
#include <benchmark/benchmark.h>
#include <cstddef>
#include <cstdint>
#include <vector>

// --- 1. the trip count must be known before the loop starts
[[gnu::noinline]] std::size_t first_over(const float* samples, std::size_t count, float limit)
{
  std::size_t i = 0;
  while (i < count && samples[i] < limit) ++i;
  return i;
}

[[gnu::noinline]] std::size_t first_over_blocks(const float* samples, std::size_t count,
                                                float limit)
{
  constexpr std::size_t block = 32;
  std::size_t i = 0;
  for (; i + block <= count; i += block) {
    int over = 0;
    for (std::size_t j = 0; j < block; ++j) over += samples[i + j] >= limit;
    if (over != 0) break;
  }
  while (i < count && samples[i] < limit) ++i;
  return i;
}

// --- 2. an iteration must not need the result of the previous one
[[gnu::noinline]] void smooth_recursive(float* samples, std::size_t count)
{
  for (std::size_t i = 1; i < count; ++i) samples[i] = 0.5f * (samples[i] + samples[i - 1]);
}

[[gnu::noinline]] void smooth_window(float* __restrict__ out, const float* in,
                                     std::size_t count)
{
  for (std::size_t i = 1; i < count; ++i) out[i] = 0.5f * (in[i] + in[i - 1]);
}

// --- 3. the buffers must not overlap
[[gnu::noinline]] void add(float* out, const float* a, const float* b, std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) out[i] = a[i] + b[i];
}

[[gnu::noinline]] void add_restrict(float* __restrict__ out, const float* a, const float* b,
                                    std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) out[i] = a[i] + b[i];
}

// --- 4. no calls the compiler cannot see into
[[gnu::noinline]] void calibrate_all(float* samples, std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) samples[i] = calibrate(samples[i]);
}

[[gnu::noinline]] void calibrate_all_inline(float* samples, std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) samples[i] = calibrate_inline(samples[i]);
}

// --- 5. floating-point additions must not be reordered
[[gnu::noinline]] float total(const float* samples, std::size_t count)
{
  float sum = 0;
  for (std::size_t i = 0; i < count; ++i) sum += samples[i];
  return sum;
}

[[gnu::noinline]] float total_simd(const float* samples, std::size_t count)
{
  float sum = 0;
#pragma omp simd reduction(+ : sum)
  for (std::size_t i = 0; i < count; ++i) sum += samples[i];
  return sum;
}

// --- the benchmarks
constexpr std::size_t buffer_size = 4096;

template<auto Checksum>
void frame_checksum(benchmark::State& state)
{
  std::vector<std::uint8_t> frame(1024, 7);
  for (auto _ : state) {
    benchmark::DoNotOptimize(frame.data());
    benchmark::DoNotOptimize(Checksum(frame));
  }
}
BENCHMARK(frame_checksum<checksum>);
BENCHMARK(frame_checksum<checksum_unrolled>);

template<auto Find>
void find_first_over(benchmark::State& state)
{
  std::vector<float> samples(buffer_size, 0.1f);
  samples.back() = 2.0f;
  float limit = 1.0f;
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(limit);
    benchmark::DoNotOptimize(Find(samples.data(), samples.size(), limit));
  }
}
BENCHMARK(find_first_over<first_over>);
BENCHMARK(find_first_over<first_over_blocks>);

void smooth_in_place(benchmark::State& state)
{
  std::vector<float> samples(buffer_size, 0.1f);
  for (auto _ : state) {
    smooth_recursive(samples.data(), samples.size());
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(smooth_in_place);

void smooth_to_output(benchmark::State& state)
{
  std::vector<float> in(buffer_size, 0.1f), out(buffer_size);
  for (auto _ : state) {
    benchmark::DoNotOptimize(in.data());
    smooth_window(out.data(), in.data(), in.size());
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(smooth_to_output);

template<auto Add>
void add_buffers(benchmark::State& state)
{
  std::vector<float> a(buffer_size, 1.0f), b(buffer_size, 2.0f), out(buffer_size);
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    Add(out.data(), a.data(), b.data(), buffer_size);
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(add_buffers<add>);
BENCHMARK(add_buffers<add_restrict>);

template<auto Calibrate>
void calibrate_buffer(benchmark::State& state)
{
  std::vector<float> samples(buffer_size, 512.0f);
  for (auto _ : state) {
    Calibrate(samples.data(), samples.size());
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(calibrate_buffer<calibrate_all>);
BENCHMARK(calibrate_buffer<calibrate_all_inline>);

template<auto Total>
void total_of_buffer(benchmark::State& state)
{
  std::vector<float> samples(buffer_size, 0.1f);
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(Total(samples.data(), samples.size()));
  }
}
BENCHMARK(total_of_buffer<total>);
BENCHMARK(total_of_buffer<total_simd>);
BENCHMARK(total_of_buffer<strict::total>);
BENCHMARK(total_of_buffer<relaxed::total>);

template<auto Magnitudes>
void magnitudes_of_spectrum(benchmark::State& state)
{
  std::vector<float> power(buffer_size, 2.0f), out(buffer_size);
  for (auto _ : state) {
    benchmark::DoNotOptimize(power.data());
    Magnitudes(out.data(), power.data(), power.size());
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(magnitudes_of_spectrum<strict::magnitudes>);
BENCHMARK(magnitudes_of_spectrum<relaxed::magnitudes>);
