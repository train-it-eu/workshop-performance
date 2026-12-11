// Exercise: Sum the samples faster
// Solution

#include "samples.h"
#include <benchmark/benchmark.h>
#include <cstddef>
#include <span>
#include <utility>

// One accumulator: every addition waits for the previous one.
double total(std::span<const double> samples)
{
  double sum = 0.0;
  for (const double s : samples) {
    sum += s;
  }
  return sum;
}

// Four accumulators: four additions are in flight at any moment.
// The result differs from total() in the last bits: floating-point addition is not associative,
// which is exactly why the compiler is not allowed to do this for us.
double total_4(std::span<const double> samples)
{
  double sum0 = 0.0, sum1 = 0.0, sum2 = 0.0, sum3 = 0.0;
  std::size_t i = 0;
  for (; i + 4 <= samples.size(); i += 4) {
    sum0 += samples[i];
    sum1 += samples[i + 1];
    sum2 += samples[i + 2];
    sum3 += samples[i + 3];
  }
  for (; i < samples.size(); ++i) sum0 += samples[i];
  return (sum0 + sum1) + (sum2 + sum3);
}

// Any number of accumulators, to find where the gain ends.
// The accumulators are the parameters of a lambda, so each one is a local variable of its own.
template<std::size_t>
using accumulator = double;

template<std::size_t... Lane>
double total_lanes_impl(std::span<const double> samples, std::index_sequence<Lane...>)
{
  constexpr std::size_t lanes = sizeof...(Lane);
  return [samples](accumulator<Lane>... sum) {
    std::size_t i = 0;
    for (; i + lanes <= samples.size(); i += lanes) {
      ((sum += samples[i + Lane]), ...);
    }
    double result = (sum + ...);
    for (; i < samples.size(); ++i) result += samples[i];
    return result;
  }(accumulator<Lane>{}...);
}

template<std::size_t Lanes>
double total_lanes(std::span<const double> samples)
{
  return total_lanes_impl(samples, std::make_index_sequence<Lanes>{});
}

template<auto Total>
void sum_samples(benchmark::State& state)
{
  const auto samples = make_samples(4096);
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(Total(samples));
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(samples.size()));
}
BENCHMARK(sum_samples<total>);
BENCHMARK(sum_samples<total_4>);
BENCHMARK(sum_samples<total_lanes<1>>);
BENCHMARK(sum_samples<total_lanes<2>>);
BENCHMARK(sum_samples<total_lanes<4>>);
BENCHMARK(sum_samples<total_lanes<8>>);
BENCHMARK(sum_samples<total_lanes<16>>);
BENCHMARK(sum_samples<total_lanes<32>>);
