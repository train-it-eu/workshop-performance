// Chapter 5, access patterns: the same data, the same amount of work, a different order.

#include "common.h"
#include <benchmark/benchmark.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <emmintrin.h>
#include <vector>

namespace {

// --- sequential, strided, random --------------------------------------------------------
// Every element of a 256 MiB array is read exactly once; only the order differs.

constexpr std::size_t big = std::size_t{1} << 25;   // 2^25 * 8 bytes = 256 MiB

const std::vector<std::uint64_t>& big_array()
{
  static const std::vector<std::uint64_t> data(big, 1);
  return data;
}

// stride in elements: 1 is sequential, 8 is one element per cache line, 512 one per page
void strided(benchmark::State& state)
{
  const auto& data = big_array();
  const auto stride = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    std::uint64_t total = 0;
    for (std::size_t first = 0; first < stride; ++first)
      for (std::size_t i = first; i < big; i += stride) total += data[i];
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(big));
}
BENCHMARK(strided)->Arg(1)->Arg(8)->Arg(64)->Arg(512)->Arg(4096)->Unit(benchmark::kMillisecond);

// a full-period linear congruential sequence: every index once, in an order no prefetcher follows
void random_order(benchmark::State& state)
{
  const auto& data = big_array();
  for (auto _ : state) {
    std::uint64_t total = 0;
    std::size_t i = 0;
    for (std::size_t n = 0; n < big; ++n) {
      total += data[i];
      i = (i * 1664525 + 1013904223) & (big - 1);
    }
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(big));
}
BENCHMARK(random_order)->Unit(benchmark::kMillisecond);

// the same random order, but the next index is not known until the current load completes
void random_dependent(benchmark::State& state)
{
  std::vector<std::uint64_t> next(big);
  for (std::size_t i = 0; i < big; ++i) next[i] = (i * 1664525 + 1013904223) & (big - 1);
  for (auto _ : state) {
    std::size_t i = 0;
    for (std::size_t n = 0; n < big; ++n) i = next[i];
    benchmark::DoNotOptimize(i);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(big));
}
BENCHMARK(random_dependent)->Unit(benchmark::kMillisecond)->Iterations(1);

// --- a matrix, by rows and by columns ---------------------------------------------------

struct matrix {
  std::size_t rows, cols;
  std::vector<double> data;
  matrix(std::size_t r, std::size_t c) : rows(r), cols(c), data(r * c, 1.0) {}
  double& operator[](std::size_t r, std::size_t c) { return data[r * cols + c]; }
  double operator[](std::size_t r, std::size_t c) const { return data[r * cols + c]; }
};

double sum_by_rows(const matrix& m)
{
  double total = 0;
  for (std::size_t r = 0; r < m.rows; ++r)
    for (std::size_t c = 0; c < m.cols; ++c) total += m[r, c];
  return total;
}

double sum_by_columns(const matrix& m)
{
  double total = 0;
  for (std::size_t c = 0; c < m.cols; ++c)
    for (std::size_t r = 0; r < m.rows; ++r) total += m[r, c];
  return total;
}

template<auto Sum>
void traverse(benchmark::State& state)
{
  const matrix m(static_cast<std::size_t>(state.range(0)), static_cast<std::size_t>(state.range(1)));
  for (auto _ : state) benchmark::DoNotOptimize(Sum(m));
  state.SetItemsProcessed(state.iterations() * state.range(0) * state.range(1));
}
BENCHMARK(traverse<sum_by_rows>)->Args({4096, 4096})->Unit(benchmark::kMillisecond);
BENCHMARK(traverse<sum_by_columns>)->Args({4096, 4096})->Unit(benchmark::kMillisecond);
// conflict misses: 512 rows, so one column is 512 cache lines, 32 KiB of them
BENCHMARK(traverse<sum_by_columns>)
    ->Args({512, 4000})->Args({512, 4032})->Args({512, 4064})->Args({512, 4088})
    ->Args({512, 4096})->Args({512, 4104})->Args({512, 4128})->Args({512, 4160})
    ->Args({512, 4200})->Unit(benchmark::kMicrosecond);

// --- loop interchange -------------------------------------------------------------------

void multiply_ijk(const matrix& a, const matrix& b, matrix& c)
{
  const std::size_t n = a.rows;
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = 0; j < n; ++j) {
      double total = 0;
      for (std::size_t k = 0; k < n; ++k) total += a[i, k] * b[k, j];   // b by columns
      c[i, j] = total;
    }
}

void multiply_ikj(const matrix& a, const matrix& b, matrix& c)
{
  const std::size_t n = a.rows;
  std::fill(c.data.begin(), c.data.end(), 0.0);
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t k = 0; k < n; ++k) {
      const double a_ik = a[i, k];
      for (std::size_t j = 0; j < n; ++j) c[i, j] += a_ik * b[k, j];   // b and c by rows
    }
}

template<auto Multiply>
void multiply(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const matrix a(n, n), b(n, n);
  matrix c(n, n);
  for (auto _ : state) {
    Multiply(a, b, c);
    benchmark::DoNotOptimize(c.data.data());
  }
}
BENCHMARK(multiply<multiply_ijk>)->Arg(256)->Arg(1024)->Unit(benchmark::kMillisecond);
BENCHMARK(multiply<multiply_ikj>)->Arg(256)->Arg(1024)->Unit(benchmark::kMillisecond);

// --- blocking ---------------------------------------------------------------------------

void transpose(const matrix& src, matrix& dst)
{
  const std::size_t n = src.rows;
  for (std::size_t r = 0; r < n; ++r)
    for (std::size_t c = 0; c < n; ++c) dst[c, r] = src[r, c];   // dst by columns
}

void transpose_blocked(const matrix& src, matrix& dst)
{
  constexpr std::size_t block = 32;
  const std::size_t n = src.rows;
  for (std::size_t rb = 0; rb < n; rb += block)
    for (std::size_t cb = 0; cb < n; cb += block)
      for (std::size_t r = rb; r < std::min(rb + block, n); ++r)
        for (std::size_t c = cb; c < std::min(cb + block, n); ++c) dst[c, r] = src[r, c];
}

template<auto Transpose>
void transposition(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const matrix src(n, n);
  matrix dst(n, n);
  for (auto _ : state) {
    Transpose(src, dst);
    benchmark::DoNotOptimize(dst.data.data());
  }
  state.SetItemsProcessed(state.iterations() * state.range(0) * state.range(0));
}
BENCHMARK(transposition<transpose>)->Arg(500)->Arg(4000)->Arg(4096)->Unit(benchmark::kMillisecond);
BENCHMARK(transposition<transpose_blocked>)->Arg(500)->Arg(4000)->Arg(4096)->Unit(benchmark::kMillisecond);

// --- software prefetch and batching -----------------------------------------------------
// A table of device records, looked up by id for every incoming event; the ids are unrelated,
// so every lookup is a cache miss, and the work on a record is long enough that the CPU does
// not get to the next lookup on its own while it waits.

struct device {
  std::uint64_t counters[8];
};
static_assert(sizeof(device) == 64);

constexpr std::size_t devices = std::size_t{1} << 22;   // 256 MiB of records

std::uint64_t process(const device& d)
{
  std::uint64_t h = 0;
  for (int round = 0; round < 3; ++round)
    for (const std::uint64_t c : d.counters) h = mix(h ^ c);
  return h;
}

struct lookups {
  std::vector<device> table;
  std::vector<std::uint32_t> ids;
  lookups() : table(devices), ids(1 << 16)
  {
    fast_rng rng;
    for (auto& d : table)
      for (auto& c : d.counters) c = rng();
    for (auto& id : ids) id = static_cast<std::uint32_t>(rng() % devices);
  }
};

const lookups& data()
{
  static const lookups l;
  return l;
}

void one_by_one(benchmark::State& state)
{
  const auto& [table, ids] = data();
  for (auto _ : state) {
    std::uint64_t total = 0;
    for (const std::uint32_t id : ids) total += process(table[id]);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(ids.size()));
}
BENCHMARK(one_by_one)->Unit(benchmark::kMillisecond);

// ask for the record needed `distance` lookups from now, then work on the current one
void prefetch_ahead(benchmark::State& state)
{
  const auto& [table, ids] = data();
  const auto distance = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    std::uint64_t total = 0;
    const std::size_t n = ids.size();
    for (std::size_t i = 0; i < n; ++i) {
      if (i + distance < n) __builtin_prefetch(&table[ids[i + distance]]);
      total += process(table[ids[i]]);
    }
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(ids.size()));
}
BENCHMARK(prefetch_ahead)->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond);

// take the events in batches: first ask for all records of the batch, then process them
void batched(benchmark::State& state)
{
  const auto& [table, ids] = data();
  const auto batch = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    std::uint64_t total = 0;
    const std::size_t n = ids.size();
    for (std::size_t first = 0; first < n; first += batch) {
      const std::size_t last = std::min(first + batch, n);
      for (std::size_t i = first; i < last; ++i) __builtin_prefetch(&table[ids[i]]);
      for (std::size_t i = first; i < last; ++i) total += process(table[ids[i]]);
    }
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(ids.size()));
}
BENCHMARK(batched)->RangeMultiplier(2)->Range(1, 256)->Unit(benchmark::kMillisecond);

// --- non-temporal stores ----------------------------------------------------------------
// Produce a large output that nobody reads back soon: a frame converted to another format.

void convert(const std::vector<std::uint64_t>& in, std::vector<std::uint64_t>& out)
{
  const std::size_t n = in.size();
  for (std::size_t i = 0; i < n; ++i) out[i] = in[i] + 1;
}

void convert_streaming(const std::vector<std::uint64_t>& in,
                       std::vector<std::uint64_t>& out)
{
  const std::size_t n = in.size();
  for (std::size_t i = 0; i < n; ++i)
    _mm_stream_si64(reinterpret_cast<long long*>(&out[i]),
                    static_cast<long long>(in[i] + 1));
  _mm_sfence();   // order the streaming stores before every later store
}

template<auto Convert>
void large_output(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const std::vector<std::uint64_t> in(n, 1);
  std::vector<std::uint64_t> out(n);
  for (auto _ : state) {
    Convert(in, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(n * sizeof(std::uint64_t)));
}
BENCHMARK(large_output<convert>)->Arg(1 << 11)->Arg(1 << 17)->Arg(1 << 24)->Unit(benchmark::kMicrosecond);
BENCHMARK(large_output<convert_streaming>)->Arg(1 << 11)->Arg(1 << 17)->Arg(1 << 24)->Unit(benchmark::kMicrosecond);

// the same, but the output is read right after it is written
template<auto Convert>
void output_read_back(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const std::vector<std::uint64_t> in(n, 1);
  std::vector<std::uint64_t> out(n);
  for (auto _ : state) {
    Convert(in, out);
    std::uint64_t total = 0;
    for (const std::uint64_t x : out) total += x;
    benchmark::DoNotOptimize(total);
  }
  state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(n * sizeof(std::uint64_t)));
}
BENCHMARK(output_read_back<convert>)->Arg(1 << 11)->Arg(1 << 17)->Unit(benchmark::kMicrosecond);
BENCHMARK(output_read_back<convert_streaming>)->Arg(1 << 11)->Arg(1 << 17)->Unit(benchmark::kMicrosecond);

}  // namespace
