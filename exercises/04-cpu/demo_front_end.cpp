// Front-end bound: the same instructions run, only their addresses change.
//
// A chain of `max_steps` functions, each calling the next. Every function carries a block of rare
// code (`rare_work`, a few hundred bytes of arithmetic) that never runs. Written in line, it spreads
// the hot instructions of the chain over about two cache lines per function; moved into a
// `[[gnu::cold]]` function, the hot parts are packed one per line and the rare code goes to
// `.text.unlikely`. The benchmark walks the last `N` functions of each chain.
#include <benchmark/benchmark.h>
#include <array>
#include <cstddef>
#include <utility>

// A block of code that never runs: a few hundred bytes of arithmetic.
template<int I, int... K>
[[gnu::always_inline]] inline int rare_work(int x, std::integer_sequence<int, K...>)
{
  ((x = (x * (2 * I + 7 * K + 1)) ^ (x >> (K % 13 + 1))), ...);
  return x;
}
template<int I>
[[gnu::always_inline]] inline int rare_work(int x)
{
  return rare_work<I>(x, std::make_integer_sequence<int, 32>{});
}

constexpr int max_steps = 4096;

// The rare work written where it is needed: in the middle of the hot code.
template<int I>
[[gnu::noinline]] int step_inline(int x, bool rare)
{
  if (rare) x = rare_work<I>(x);
  return step_inline<I + 1>(x + I, rare);
}
template<>
[[gnu::noinline]] int step_inline<max_steps>(int x, bool) { return x; }

// The same, moved into a function of its own that the compiler is told is cold.
template<int I>
[[gnu::cold, gnu::noinline]] int rare_path(int x) { return rare_work<I>(x); }

template<int I>
[[gnu::noinline]] int step_split(int x, bool rare)
{
  if (rare) x = rare_path<I>(x);
  return step_split<I + 1>(x + I, rare);
}
template<>
[[gnu::noinline]] int step_split<max_steps>(int x, bool) { return x; }

using step_fn = int (*)(int, bool);
template<template<int> class F, int... I>
constexpr std::array<step_fn, sizeof...(I)> make_table(std::integer_sequence<int, I...>) { return {F<I>::ptr...}; }
template<int I> struct inline_ptr { static constexpr step_fn ptr = &step_inline<I>; };
template<int I> struct split_ptr { static constexpr step_fn ptr = &step_split<I>; };

const auto inline_table = make_table<inline_ptr>(std::make_integer_sequence<int, max_steps>{});
const auto split_table = make_table<split_ptr>(std::make_integer_sequence<int, max_steps>{});

template<const auto& Table>
void walk(benchmark::State& state)
{
  const auto n = static_cast<int>(state.range(0));
  bool rare = false;
  benchmark::DoNotOptimize(rare);
  const step_fn first = Table[max_steps - n];
  for (auto _ : state) {
    int x = first(1, rare);
    benchmark::DoNotOptimize(x);
  }
  state.SetItemsProcessed(state.iterations() * n);
}
BENCHMARK(walk<inline_table>)->RangeMultiplier(2)->Range(64, max_steps);
BENCHMARK(walk<split_table>)->RangeMultiplier(2)->Range(64, max_steps);
BENCHMARK_MAIN();
