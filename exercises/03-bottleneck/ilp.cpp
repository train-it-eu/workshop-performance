// How much work fits in one loop iteration before the loop gets slower?
//
// Every loop reads the same two values per iteration. The vectorizer is switched off on purpose:
// this benchmark is about how many scalar instructions one core executes at the same time.

#include "samples.h"
#include <benchmark/benchmark.h>
#include <cstdint>
#include <span>

#if defined(__clang__)
#define SCALAR_LOOP _Pragma("clang loop vectorize(disable) interleave(disable) unroll(disable)")
#else
#define SCALAR_LOOP _Pragma("GCC novector") _Pragma("GCC unroll 0")
#endif

using values = std::span<const std::uint64_t>;

void one_addition(benchmark::State& state)
{
  const auto va = make_values(1024, 1), vb = make_values(1024, 2);
  const values a = va, b = vb;
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    std::uint64_t s1 = 0;
    SCALAR_LOOP
    for (std::size_t i = 0; i < a.size(); ++i) {
      s1 += a[i] + b[i];
    }
    benchmark::DoNotOptimize(s1);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(a.size()));
}
BENCHMARK(one_addition);

void addition_and_multiplication(benchmark::State& state)
{
  const auto va = make_values(1024, 1), vb = make_values(1024, 2);
  const values a = va, b = vb;
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    std::uint64_t s1 = 0, s2 = 0;
    SCALAR_LOOP
    for (std::size_t i = 0; i < a.size(); ++i) {
      s1 += a[i] + b[i];
      s2 += a[i] * b[i];
    }
    benchmark::DoNotOptimize(s1);
    benchmark::DoNotOptimize(s2);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(a.size()));
}
BENCHMARK(addition_and_multiplication);

void four_operations(benchmark::State& state)
{
  const auto va = make_values(1024, 1), vb = make_values(1024, 2);
  const values a = va, b = vb;
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    std::uint64_t s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    SCALAR_LOOP
    for (std::size_t i = 0; i < a.size(); ++i) {
      s1 += a[i] + b[i];
      s2 += a[i] * b[i];
      s3 += a[i] << 2;
      s4 += b[i] - a[i];
    }
    benchmark::DoNotOptimize(s1);
    benchmark::DoNotOptimize(s2);
    benchmark::DoNotOptimize(s3);
    benchmark::DoNotOptimize(s4);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(a.size()));
}
BENCHMARK(four_operations);

void eight_operations(benchmark::State& state)
{
  const auto va = make_values(1024, 1), vb = make_values(1024, 2);
  const values a = va, b = vb;
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    std::uint64_t s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, s8 = 0;
    SCALAR_LOOP
    for (std::size_t i = 0; i < a.size(); ++i) {
      s1 += a[i] + b[i];
      s2 += a[i] * b[i];
      s3 += a[i] << 2;
      s4 += b[i] - a[i];
      s5 += b[i] << 1;
      s6 += b[i] ^ a[i];
      s7 += a[i] & b[i];
      s8 += a[i] | b[i];
    }
    benchmark::DoNotOptimize(s1);
    benchmark::DoNotOptimize(s2);
    benchmark::DoNotOptimize(s3);
    benchmark::DoNotOptimize(s4);
    benchmark::DoNotOptimize(s5);
    benchmark::DoNotOptimize(s6);
    benchmark::DoNotOptimize(s7);
    benchmark::DoNotOptimize(s8);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(a.size()));
}
BENCHMARK(eight_operations);

// The same amount of arithmetic as four_operations, but every operation needs the previous result.
void four_operations_chained(benchmark::State& state)
{
  const auto va = make_values(1024, 1), vb = make_values(1024, 2);
  const values a = va, b = vb;
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    std::uint64_t s = 0;
    SCALAR_LOOP
    for (std::size_t i = 0; i < a.size(); ++i) {
      s = ((s + a[i]) * b[i] - a[i]) * b[i];
    }
    benchmark::DoNotOptimize(s);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(a.size()));
}
BENCHMARK(four_operations_chained);

// The clock rate this core really runs at, to turn nanoseconds into cycles: a chain of integer
// multiplications, 3 cycles each on current x86 cores, that no hardware can overlap.
void clock_rate(benchmark::State& state)
{
  constexpr std::int64_t multiplications = 1024;
  std::uint64_t x = 3;
  for (auto _ : state) {
    for (std::int64_t i = 0; i < multiplications / 8; ++i) {
#if defined(__x86_64__)
      asm volatile("imul %0, %0\n\timul %0, %0\n\timul %0, %0\n\timul %0, %0\n\t"
                   "imul %0, %0\n\timul %0, %0\n\timul %0, %0\n\timul %0, %0" : "+r"(x));
#endif
    }
  }
  benchmark::DoNotOptimize(x);
  // 3 cycles per multiplication: printed as cycles per second, so 4.4G/s is 4.4 GHz
  state.counters["cycles"] = benchmark::Counter(
    static_cast<double>(state.iterations() * multiplications) * 3, benchmark::Counter::kIsRate);
}
BENCHMARK(clock_rate);
