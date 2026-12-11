// Exercise: A benchmark that lies
//
// Three engineers measured the same function, checksum() of a 1 KiB telemetry frame,
// and reported three different numbers. They cannot all be right.
//
// Run the benchmarks and find out what each of them really measures. Then write the
// benchmark that reports the cost of checksum() itself, and use it to answer the
// question the team is arguing about: is checksum_unrolled() worth having?

#include "checksum.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

constexpr std::size_t frame_size = 1024;

std::vector<std::uint8_t> make_frame()
{
  std::vector<std::uint8_t> frame(frame_size);
  std::mt19937 gen{42};
  std::ranges::generate(frame, [&] { return static_cast<std::uint8_t>(gen()); });
  return frame;
}

void first_engineer(benchmark::State& state)
{
  const auto frame = make_frame();
  for (auto _ : state) {
    checksum(frame);
  }
}
BENCHMARK(first_engineer);

void second_engineer(benchmark::State& state)
{
  for (auto _ : state) {
    const auto frame = make_frame();
    benchmark::DoNotOptimize(checksum(frame));
  }
}
BENCHMARK(second_engineer);

void third_engineer(benchmark::State& state)
{
  for (auto _ : state) {
    state.PauseTiming();
    const auto frame = make_frame();
    state.ResumeTiming();
    benchmark::DoNotOptimize(checksum(frame));
  }
}
BENCHMARK(third_engineer);
