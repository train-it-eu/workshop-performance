// Branches: the same loops over input the predictor can and cannot learn.
// The numbers on the slides of the "Branches" section come from this file.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <vector>

namespace {

constexpr std::size_t count = 256 * 1024;

enum class order { random, sorted };

std::vector<int> make_samples(order o)
{
  std::vector<int> samples(count);
  std::mt19937 gen(42);
  std::uniform_int_distribution<int> dist(0, 255);
  for (auto& s : samples) s = dist(gen);
  if (o == order::sorted) std::ranges::sort(samples);
  return samples;
}

// --- a filter: copy the samples above a threshold ---------------------------------------

[[gnu::noinline]] std::size_t filter_branch(const std::vector<int>& in, int threshold, int* out)
{
  std::size_t n = 0;
  for (const int s : in) {
    if (s >= threshold) out[n++] = s;
  }
  return n;
}

[[gnu::noinline]] std::size_t filter_branchless(const std::vector<int>& in, int threshold, int* out)
{
  std::size_t n = 0;
  for (const int s : in) {
    out[n] = s;
    n += (s >= threshold);
  }
  return n;
}

template<auto Filter>
void filter(benchmark::State& state, order o, int threshold)
{
  const auto samples = make_samples(o);
  std::vector<int> out(count + 1);
  for (auto _ : state) {
    auto n = Filter(samples, threshold, out.data());
    benchmark::DoNotOptimize(n);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK_CAPTURE(filter<filter_branch>, random, order::random, 128);
BENCHMARK_CAPTURE(filter<filter_branch>, sorted, order::sorted, 128);
BENCHMARK_CAPTURE(filter<filter_branchless>, random, order::random, 128);
BENCHMARK_CAPTURE(filter<filter_branchless>, sorted, order::sorted, 128);

// The same filter, sweeping the share of samples that pass (random order).
template<auto Filter>
void filter_selectivity(benchmark::State& state)
{
  const auto samples = make_samples(order::random);
  const int threshold = 256 - static_cast<int>(state.range(0)) * 256 / 100;
  std::vector<int> out(count + 1);
  for (auto _ : state) {
    auto n = Filter(samples, threshold, out.data());
    benchmark::DoNotOptimize(n);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(filter_selectivity<filter_branch>)->DenseRange(0, 100, 10)->Arg(1)->Arg(5)->Arg(95)->Arg(99);
BENCHMARK(filter_selectivity<filter_branchless>)->DenseRange(0, 100, 10)->Arg(1)->Arg(5)->Arg(95)->Arg(99);

// --- a conditional sum: what the compiler does on its own -------------------------------

[[gnu::noinline]] long sum_above(const std::vector<int>& in, int threshold)
{
  long sum = 0;
  for (const int s : in) {
    if (s >= threshold) sum += s;
  }
  return sum;
}

void conditional_sum(benchmark::State& state, order o)
{
  const auto samples = make_samples(o);
  for (auto _ : state) {
    auto sum = sum_above(samples, 128);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK_CAPTURE(conditional_sum, random, order::random);
BENCHMARK_CAPTURE(conditional_sum, sorted, order::sorted);

// --- two destinations: select with an index instead of a jump ---------------------------

struct totals {
  long accepted = 0;
  long rejected = 0;
};

[[gnu::noinline]] totals split_branch(const std::vector<int>& in, const std::vector<char>& ok)
{
  totals t;
  for (std::size_t i = 0; i < in.size(); ++i) {
    if (ok[i])
      t.accepted += in[i];
    else
      t.rejected += in[i];
  }
  return t;
}

[[gnu::noinline]] totals split_indexed(const std::vector<int>& in, const std::vector<char>& ok)
{
  std::array<long, 2> t{};
  for (std::size_t i = 0; i < in.size(); ++i) t[ok[i]] += in[i];
  return {.accepted = t[1], .rejected = t[0]};
}

std::vector<char> make_flags(double share, unsigned seed)
{
  std::vector<char> flags(count);
  std::mt19937 gen(seed);
  std::bernoulli_distribution dist(share);
  for (auto& f : flags) f = dist(gen);
  return flags;
}

template<auto Split>
void split(benchmark::State& state, double share)
{
  const auto samples = make_samples(order::random);
  const auto ok = make_flags(share, 7);
  for (auto _ : state) {
    auto t = Split(samples, ok);
    benchmark::DoNotOptimize(t);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK_CAPTURE(split<split_branch>, half, 0.5);
BENCHMARK_CAPTURE(split<split_branch>, all, 1.0);
BENCHMARK_CAPTURE(split<split_indexed>, half, 0.5);
BENCHMARK_CAPTURE(split<split_indexed>, all, 1.0);

// --- the false branch: a condition that is always true, made of two that are random -----

[[gnu::noinline]] std::size_t count_logical(const std::vector<char>& a, const std::vector<char>& b, int* out)
{
  std::size_t n = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i] || b[i]) out[n++] = static_cast<int>(i);
  }
  return n;
}

[[gnu::noinline]] std::size_t count_bitwise(const std::vector<char>& a, const std::vector<char>& b, int* out)
{
  std::size_t n = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i] | b[i]) out[n++] = static_cast<int>(i);
  }
  return n;
}

template<auto Count>
void false_branch(benchmark::State& state)
{
  const auto a = make_flags(0.5, 7);
  auto b = a;
  for (auto& f : b) f = !f;  // a[i] || b[i] is true for every i
  std::vector<int> out(count + 1);
  for (auto _ : state) {
    auto n = Count(a, b, out.data());
    benchmark::DoNotOptimize(n);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(false_branch<count_logical>);
BENCHMARK(false_branch<count_bitwise>);

// --- a lookup table against a loop the compiler vectorizes ------------------------------

[[gnu::noinline]] void clamp_conditional(std::vector<std::uint8_t>& pixels)
{
  for (auto& p : pixels) p = p < 128 ? p : 128;
}

constexpr auto clamp_table = [] {
  std::array<std::uint8_t, 256> table{};
  for (std::size_t i = 0; i < table.size(); ++i) table[i] = static_cast<std::uint8_t>(i < 128 ? i : 128);
  return table;
}();

[[gnu::noinline]] void clamp_lookup(std::vector<std::uint8_t>& pixels)
{
  for (auto& p : pixels) p = clamp_table[p];
}

template<auto Clamp>
void clamp(benchmark::State& state)
{
  std::vector<std::uint8_t> source(count);
  std::mt19937 gen(42);
  for (auto& p : source) p = static_cast<std::uint8_t>(gen());
  auto pixels = source;
  for (auto _ : state) {
    Clamp(pixels);
    benchmark::DoNotOptimize(pixels.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(clamp<clamp_conditional>);
BENCHMARK(clamp<clamp_lookup>);

// --- [[likely]] and [[unlikely]]: a hint for the layout of the code -----------------------

struct frame {
  std::uint32_t payload;
  bool corrupted;
};

// The rare path: too large to be worth inlining into the loop.
[[gnu::noinline]] std::uint32_t repair(const frame& f) { return f.payload ^ 0x5a5a5a5au; }

[[gnu::noinline]] std::uint64_t checksum_no_hint(const std::vector<frame>& frames)
{
  std::uint64_t sum = 0;
  for (const auto& f : frames) {
    if (f.corrupted)
      sum += repair(f);
    else
      sum += f.payload;
  }
  return sum;
}

[[gnu::noinline]] std::uint64_t checksum_unlikely(const std::vector<frame>& frames)
{
  std::uint64_t sum = 0;
  for (const auto& f : frames) {
    if (f.corrupted) [[unlikely]]
      sum += repair(f);
    else
      sum += f.payload;
  }
  return sum;
}

// The hint the wrong way round.
[[gnu::noinline]] std::uint64_t checksum_likely(const std::vector<frame>& frames)
{
  std::uint64_t sum = 0;
  for (const auto& f : frames) {
    if (f.corrupted) [[likely]]
      sum += repair(f);
    else
      sum += f.payload;
  }
  return sum;
}

template<auto Checksum>
void hint(benchmark::State& state)
{
  std::vector<frame> frames(count);
  std::mt19937 gen(42);
  std::bernoulli_distribution corrupted(0.001);
  for (auto& f : frames) f = {static_cast<std::uint32_t>(gen()), corrupted(gen)};
  for (auto _ : state) {
    auto sum = Checksum(frames);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(hint<checksum_no_hint>);
BENCHMARK(hint<checksum_unlikely>);
BENCHMARK(hint<checksum_likely>);

}  // namespace
