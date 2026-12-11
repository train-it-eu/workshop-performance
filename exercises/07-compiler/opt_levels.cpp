// The same four kernels at every optimization level, and for three instruction sets.

#include "flag_kernels.h"
#include <benchmark/benchmark.h>
#include <random>
#include <string>

template<auto Count>
void count_readings(benchmark::State& state)
{
  std::vector<reading> readings(4096);
  std::mt19937 gen{42};
  for (std::uint32_t i = 0; auto& r : readings) r = {i++, static_cast<std::int32_t>(gen() % 2000)};
  double low = 20.0, high = 80.0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(readings.data());
    benchmark::DoNotOptimize(low);
    benchmark::DoNotOptimize(Count(readings, low, high));
  }
}

template<auto Gain>
void gain_buffer(benchmark::State& state)
{
  std::vector<float> samples(4096, 1.0f);
  float gain = 1.0001f;
  for (auto _ : state) {
    benchmark::DoNotOptimize(gain);
    Gain(samples, gain);
    benchmark::DoNotOptimize(samples.data());
  }
}

template<auto Sum>
void sum_line(benchmark::State& state)
{
  std::string line;
  std::mt19937 gen{42};
  while (line.size() < 4096) line += std::to_string(gen() % 100000) + ',';
  for (auto _ : state) {
    benchmark::DoNotOptimize(line.data());
    benchmark::DoNotOptimize(Sum(line));
  }
}

template<auto Sum>
void sum_windows(benchmark::State& state)
{
  // 1024 windows of 5 to 8 samples, in one buffer.
  std::vector<std::int32_t> samples(8192, 3);
  std::vector<std::uint8_t> lengths(1024);
  std::mt19937 gen{42};
  for (auto& length : lengths) length = static_cast<std::uint8_t>(5 + gen() % 4);
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    std::int64_t sum = 0;
    for (std::size_t i = 0; i < lengths.size(); ++i)
      sum += Sum(std::span{samples}.subspan(i * 8, lengths[i]));
    benchmark::DoNotOptimize(sum);
  }
}

#define REGISTER_KERNELS(variant)                         \
  BENCHMARK(count_readings<variant::count_in_range>);     \
  BENCHMARK(gain_buffer<variant::apply_gain>);            \
  BENCHMARK(sum_line<variant::sum_fields>);               \
  BENCHMARK(sum_windows<variant::sum_window>);

REGISTER_KERNELS(O0)
REGISTER_KERNELS(Og)
REGISTER_KERNELS(O1)
REGISTER_KERNELS(O2)
REGISTER_KERNELS(O3)
REGISTER_KERNELS(Os)
REGISTER_KERNELS(O2_avx2)
REGISTER_KERNELS(O3_avx2)
REGISTER_KERNELS(O3_native)
