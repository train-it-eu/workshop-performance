// A tour of Google Benchmark: arguments and ranges, complexity, counters, fixtures,
// and three ways to keep the setup of an iteration out of the measurement.
//
//   ./benchmark_tour --benchmark_list_tests
//   ./benchmark_tour --benchmark_filter=median
//   ./benchmark_tour --benchmark_filter='sort.*/64$' --benchmark_repetitions=10

#include <benchmark/benchmark.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <random>
#include <vector>

std::vector<double> make_window(std::size_t size)
{
  std::vector<double> window(size);
  std::mt19937_64 gen{2026};
  std::normal_distribution<double> reading{20.0, 4.0};
  std::ranges::generate(window, [&] { return reading(gen); });
  return window;
}

// --- arguments, ranges and complexity -----------------------------------------------------

// The median of a window of readings, two ways. Both take the window by value: they reorder it.
double median_sort(std::vector<double> window)
{
  std::ranges::sort(window);
  return window[window.size() / 2];
}

double median_select(std::vector<double> window)
{
  const auto middle = window.begin() + static_cast<std::ptrdiff_t>(window.size() / 2);
  std::ranges::nth_element(window, middle);
  return *middle;
}

template<auto Median>
void median(benchmark::State& state)
{
  const auto size = static_cast<std::size_t>(state.range(0));
  auto window = make_window(size);
  for (auto _ : state) {
    benchmark::DoNotOptimize(window.data());
    benchmark::DoNotOptimize(Median(window));
  }
  state.SetComplexityN(state.range(0));
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(median<median_sort>)->RangeMultiplier(8)->Range(64, 1 << 18)->Complexity();
BENCHMARK(median<median_select>)->RangeMultiplier(8)->Range(64, 1 << 18)->Complexity();

// --- a fixture: the same data for several benchmarks ---------------------------------------

class sorted_window : public benchmark::Fixture {
public:
  std::vector<double> window;
  void SetUp(const benchmark::State& state) override
  {
    window = make_window(static_cast<std::size_t>(state.range(0)));
    std::ranges::sort(window);
  }
  void TearDown(const benchmark::State&) override { window.clear(); }
};

BENCHMARK_DEFINE_F(sorted_window, binary_search)(benchmark::State& state)
{
  double reading = 20.0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(reading);
    benchmark::DoNotOptimize(std::ranges::lower_bound(window, reading));
  }
}
BENCHMARK_REGISTER_F(sorted_window, binary_search)->Arg(1024)->Arg(1 << 20);

BENCHMARK_DEFINE_F(sorted_window, linear_search)(benchmark::State& state)
{
  double reading = 20.0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(reading);
    benchmark::DoNotOptimize(std::ranges::find_if(window, [=](double r) { return r >= reading; }));
  }
}
BENCHMARK_REGISTER_F(sorted_window, linear_search)->Arg(1024)->Arg(1 << 20);

// --- setup that has to be repeated in every iteration ------------------------------------

// Sorting in place destroys its input: every iteration needs a fresh, unsorted copy.

// 1. The copy is measured together with the sort.
void sort_with_copy(benchmark::State& state)
{
  const auto window = make_window(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    auto copy = window;
    std::ranges::sort(copy);
    benchmark::DoNotOptimize(copy.data());
  }
}
BENCHMARK(sort_with_copy)->Arg(64)->Arg(4096);

// 1b. The copy alone: the baseline to subtract from 1.
void copy_only(benchmark::State& state)
{
  const auto window = make_window(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    auto copy = window;
    benchmark::DoNotOptimize(copy.data());
  }
}
BENCHMARK(copy_only)->Arg(64)->Arg(4096);

// 2. The library's clock is stopped for the copy.
void sort_paused(benchmark::State& state)
{
  const auto window = make_window(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    state.PauseTiming();
    auto copy = window;
    state.ResumeTiming();
    std::ranges::sort(copy);
    benchmark::DoNotOptimize(copy.data());
  }
}
BENCHMARK(sort_paused)->Arg(64)->Arg(4096);

// 2b. What stopping and starting the library's clock costs when nothing is done in between.
void pause_resume_only(benchmark::State& state)
{
  for (auto _ : state) {
    state.PauseTiming();
    state.ResumeTiming();
  }
}
BENCHMARK(pause_resume_only);

// 3. Our own clock around the sort, reported to the library.
void sort_manual_time(benchmark::State& state)
{
  const auto window = make_window(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    auto copy = window;
    const auto start = std::chrono::steady_clock::now();
    std::ranges::sort(copy);
    const auto end = std::chrono::steady_clock::now();
    benchmark::DoNotOptimize(copy.data());
    state.SetIterationTime(std::chrono::duration<double>(end - start).count());
  }
}
BENCHMARK(sort_manual_time)->Arg(64)->Arg(4096)->UseManualTime();
