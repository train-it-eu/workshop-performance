// Exercise: The benchmark and the field disagree
//
// find_bursts() analyses a recorded signal. This benchmark says it costs well under a
// nanosecond per sample, and the number went into the specification of the product.
//
// In the field the same binary, on the same CPU, analyses recordings of several minutes,
// and it is reported to be several times slower per sample than the specification says.
//
// Find out who is right. Change the benchmark so that its number can be trusted for the
// recordings the field analyses, and find an experiment that tells you what the
// difference is caused by.

#include "signal.h"
#include <benchmark/benchmark.h>

void bursts(benchmark::State& state)
{
  const auto samples = record_noise(1024);
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(find_bursts(samples, 300, 700));
  }
  // reported as the time per sample
  state.counters["per_sample"] =
    benchmark::Counter(static_cast<double>(state.iterations() * samples.size()),
                       benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}
BENCHMARK(bursts);
