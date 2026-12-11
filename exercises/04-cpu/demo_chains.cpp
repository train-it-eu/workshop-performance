// Dependency chains: the same reduction with one chain and with several.
// The numbers on the slides of the "Dependency chains" section come from this file.

#include "reduce.h"
#include <benchmark/benchmark.h>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace {

constexpr std::size_t count = 4096;  // 32 KiB of double: stays in the L1 data cache

std::vector<double> make_samples()
{
  std::vector<double> samples(count);
  std::mt19937 gen(42);
  std::uniform_real_distribution<double> dist(-1.0, 1.0);
  for (auto& s : samples) s = dist(gen);
  return samples;
}

[[gnu::noinline]] double sum_1(std::span<const double> samples)
{
  double sum = 0.0;
  for (const double s : samples) sum += s;
  return sum;
}

[[gnu::noinline]] double sum_2(std::span<const double> samples)
{
  double s0 = 0.0, s1 = 0.0;
  std::size_t i = 0;
  for (; i + 2 <= samples.size(); i += 2) {
    s0 += samples[i];
    s1 += samples[i + 1];
  }
  for (; i < samples.size(); ++i) s0 += samples[i];
  return s0 + s1;
}

[[gnu::noinline]] double sum_4(std::span<const double> samples)
{
  double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
  std::size_t i = 0;
  for (; i + 4 <= samples.size(); i += 4) {
    s0 += samples[i];
    s1 += samples[i + 1];
    s2 += samples[i + 2];
    s3 += samples[i + 3];
  }
  for (; i < samples.size(); ++i) s0 += samples[i];
  return (s0 + s1) + (s2 + s3);
}

[[gnu::noinline]] double sum_8(std::span<const double> samples)
{
  double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0, s4 = 0.0, s5 = 0.0, s6 = 0.0, s7 = 0.0;
  std::size_t i = 0;
  for (; i + 8 <= samples.size(); i += 8) {
    s0 += samples[i];
    s1 += samples[i + 1];
    s2 += samples[i + 2];
    s3 += samples[i + 3];
    s4 += samples[i + 4];
    s5 += samples[i + 5];
    s6 += samples[i + 6];
    s7 += samples[i + 7];
  }
  for (; i < samples.size(); ++i) s0 += samples[i];
  return ((s0 + s1) + (s2 + s3)) + ((s4 + s5) + (s6 + s7));
}

[[gnu::noinline]] std::int64_t sum_integers(std::span<const std::int64_t> samples)
{
  std::int64_t sum = 0;
  for (const auto s : samples) sum += s;
  return sum;
}

template<auto Sum>
void reduction(benchmark::State& state)
{
  const auto samples = make_samples();
  for (auto _ : state) {
    auto sum = Sum(samples);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(reduction<sum_1>);
BENCHMARK(reduction<sum_2>);
BENCHMARK(reduction<sum_4>);
BENCHMARK(reduction<sum_8>);
BENCHMARK(reduction<sum_strict>);
BENCHMARK(reduction<sum_reordered>);

// The same loops over 64 MiB: the additions now wait for memory, not for each other.
template<auto Sum>
void reduction_out_of_cache(benchmark::State& state)
{
  constexpr std::size_t large = 8 * 1024 * 1024;
  std::vector<double> samples(large);
  std::mt19937 gen(42);
  std::uniform_real_distribution<double> dist(-1.0, 1.0);
  for (auto& s : samples) s = dist(gen);
  for (auto _ : state) {
    auto sum = Sum(samples);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * large);
}
BENCHMARK(reduction_out_of_cache<sum_1>)->Unit(benchmark::kMillisecond);
BENCHMARK(reduction_out_of_cache<sum_4>)->Unit(benchmark::kMillisecond);
BENCHMARK(reduction_out_of_cache<sum_8>)->Unit(benchmark::kMillisecond);

void reduction_integers(benchmark::State& state)
{
  std::vector<std::int64_t> samples(count);
  std::mt19937 gen(42);
  for (auto& s : samples) s = static_cast<std::int64_t>(gen() % 1000);
  for (auto _ : state) {
    auto sum = sum_integers(samples);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(reduction_integers);

// A chain that cannot be split: every step needs the previous result.
[[gnu::noinline]] std::uint64_t hash_fnv1a(std::span<const std::uint8_t> bytes)
{
  std::uint64_t hash = 0xcbf29ce484222325u;
  for (const auto b : bytes) hash = (hash ^ b) * 0x100000001b3u;
  return hash;
}

void chain_hash(benchmark::State& state)
{
  std::vector<std::uint8_t> bytes(count);
  std::mt19937 gen(42);
  for (auto& b : bytes) b = static_cast<std::uint8_t>(gen());
  for (auto _ : state) {
    auto hash = hash_fnv1a(bytes);
    benchmark::DoNotOptimize(hash);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(chain_hash);

}  // namespace
