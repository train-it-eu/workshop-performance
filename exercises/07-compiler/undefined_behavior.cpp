// A signed index cannot overflow; an unsigned one wraps around, and the compiler has to
// generate code that is right when it does.
// Built with -O3: gcc vectorizes loops like these only from that level up.

#include <benchmark/benchmark.h>
#include <cstddef>
#include <vector>

[[gnu::noinline]] void scale_tail_unsigned(int* samples, unsigned count, unsigned offset)
{
  for (unsigned i = 0; i < count; ++i) samples[i + offset] *= 3;
}

[[gnu::noinline]] void scale_tail_int(int* samples, int count, int offset)
{
  for (int i = 0; i < count; ++i) samples[i + offset] *= 3;
}

[[gnu::noinline]] void scale_tail_size_t(int* samples, std::size_t count, std::size_t offset)
{
  for (std::size_t i = 0; i < count; ++i) samples[i + offset] *= 3;
}

template<auto Scale>
void scale_tail(benchmark::State& state)
{
  std::vector<int> samples(4096 + 16, 1);
  int offset = 16;
  for (auto _ : state) {
    benchmark::DoNotOptimize(offset);
    Scale(samples.data(), 4096, offset);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(scale_tail<scale_tail_unsigned>);
BENCHMARK(scale_tail<scale_tail_int>);
BENCHMARK(scale_tail<scale_tail_size_t>);
