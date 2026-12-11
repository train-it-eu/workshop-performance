// Exercise: A benchmark that lies
// Solution

#include "checksum.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

std::vector<std::uint8_t> make_frame(std::size_t size)
{
  std::vector<std::uint8_t> frame(size);
  std::mt19937 gen{42};
  std::ranges::generate(frame, [&] { return static_cast<std::uint8_t>(gen()); });
  return frame;
}

template<auto Checksum>
void frame_checksum(benchmark::State& state)
{
  // The input is prepared once, outside of the measured loop...
  auto frame = make_frame(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    // ...the compiler must assume somebody changed it...
    benchmark::DoNotOptimize(frame.data());
    // ...and that somebody reads the result.
    benchmark::DoNotOptimize(Checksum(frame));
  }
  state.SetBytesProcessed(state.iterations() * state.range(0));
}
BENCHMARK(frame_checksum<checksum>)->Arg(64)->Arg(1024)->Arg(16 * 1024);
BENCHMARK(frame_checksum<checksum_unrolled>)->Arg(64)->Arg(1024)->Arg(16 * 1024);
