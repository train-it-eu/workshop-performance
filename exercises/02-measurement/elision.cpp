// What the compiler leaves of a benchmark: seven ways to measure phase(), three divisions.
// Run it, then read the loops:  objdump -d --no-show-raw-insn -C -M intel elision | less

#include "schedule.h"
#include <benchmark/benchmark.h>
#include <array>
#include <cstdint>
#include <random>
#include <span>

// 1. Nobody reads the result.
void unused_result(benchmark::State& state)
{
  const schedule s = load_schedule();
  const std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    phase(timestamp, s);
  }
}
BENCHMARK(unused_result);

// 2. The result is read, and the input is a constant the compiler can see.
void constant_input(benchmark::State& state)
{
  constexpr schedule s{.hyperperiod = 1'000'003, .cycle = 5'003, .slot = 251};
  for (auto _ : state) {
    benchmark::DoNotOptimize(phase(1'765'000'000'123'456'789, s));
  }
}
BENCHMARK(constant_input);

// 3. The result is stored in a volatile object.
void volatile_sink(benchmark::State& state)
{
  const schedule s = load_schedule();
  const std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    volatile std::uint64_t sink = phase(timestamp, s);
    static_cast<void>(sink);
  }
}
BENCHMARK(volatile_sink);

// 4. A hand-written "somebody reads this": an empty assembly statement taking the value as an input.
template<typename T>
[[gnu::always_inline]] inline void keep(const T& value)
{
  asm volatile("" : : "r,m"(value));
}

void keep_result(benchmark::State& state)
{
  const schedule s = load_schedule();
  const std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    keep(phase(timestamp, s));
  }
}
BENCHMARK(keep_result);

// 5. The library's version of the same.
void do_not_optimize_result(benchmark::State& state)
{
  const schedule s = load_schedule();
  const std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    benchmark::DoNotOptimize(phase(timestamp, s));
  }
}
BENCHMARK(do_not_optimize_result);

// 6. Hand-written again: somebody knows where the input lives, and all memory may have changed.
[[gnu::always_inline]] inline void clobber_memory()
{
  asm volatile("" : : : "memory");
}

void keep_and_clobber(benchmark::State& state)
{
  const schedule s = load_schedule();
  std::uint64_t timestamp = receive_timestamp();
  keep(&timestamp);
  for (auto _ : state) {
    keep(phase(timestamp, s));
    clobber_memory();
  }
}
BENCHMARK(keep_and_clobber);

// 7. The library's version: the input may have changed, and the result is read.
void do_not_optimize_both(benchmark::State& state)
{
  const schedule s = load_schedule();
  std::uint64_t timestamp = receive_timestamp();
  for (auto _ : state) {
    benchmark::DoNotOptimize(timestamp);
    benchmark::DoNotOptimize(phase(timestamp, s));
  }
}
BENCHMARK(do_not_optimize_both);

// --- and once more, with the sum of a 16-byte header --------------------------------------

using header = std::array<std::uint8_t, 16>;

[[gnu::noinline]] header receive_header()
{
  header h;
  std::mt19937 gen{42};
  for (auto& byte : h) byte = static_cast<std::uint8_t>(gen());
  return h;
}

inline std::uint32_t sum(std::span<const std::uint8_t> bytes)
{
  std::uint32_t result = 0;
  for (const std::uint8_t byte : bytes) result += byte;
  return result;
}

// 8. The library reads the result; the header is a local object nobody else can reach.
void header_result_only(benchmark::State& state)
{
  const header h = receive_header();
  for (auto _ : state) {
    benchmark::DoNotOptimize(sum(h));
  }
}
BENCHMARK(header_result_only);

// 9. The header may have changed, and the result is read.
void header_both(benchmark::State& state)
{
  header h = receive_header();
  for (auto _ : state) {
    benchmark::DoNotOptimize(h);
    benchmark::DoNotOptimize(sum(h));
  }
}
BENCHMARK(header_both);
