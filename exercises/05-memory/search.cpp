// Chapter 5: the same search, three layouts of the same sorted keys; and a lookup that needs
// no search at all.

#include "common.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <vector>

namespace {

std::vector<std::uint32_t> sorted_keys(std::size_t n)
{
  std::vector<std::uint32_t> keys(n);
  for (std::size_t i = 0; i < n; ++i) keys[i] = static_cast<std::uint32_t>(2 * i + 1);
  return keys;
}

// --- 1. std::lower_bound on a sorted array ----------------------------------------------

std::uint32_t search_sorted(const std::vector<std::uint32_t>& keys, std::uint32_t x)
{
  return *std::lower_bound(keys.begin(), keys.end(), x);
}

// --- 2. the same array, a loop without a branch to mispredict ----------------------------

std::uint32_t search_branchless(const std::vector<std::uint32_t>& keys, std::uint32_t x)
{
  const std::uint32_t* base = keys.data();
  std::size_t n = keys.size();
  while (n > 1) {
    const std::size_t half = n / 2;
    base += (base[half - 1] < x) * half;   // arithmetic instead of a jump
    n -= half;
  }
  return *base;
}

// --- 3. the Eytzinger layout: the search tree stored level by level ----------------------
//
// tree[1] is the root, the children of tree[k] are tree[2k] and tree[2k + 1]. The first
// levels, which every search visits, share a few cache lines; the four grandchildren of the
// grandchildren of any node sit next to each other, so they can be prefetched together.

class eytzinger {
  // 64-byte aligned, so that tree_[16k] .. tree_[16k + 15] are exactly one cache line
  struct aligned_free {
    void operator()(std::uint32_t* p) const { std::free(p); }
  };
  std::size_t size_;
  std::unique_ptr<std::uint32_t[], aligned_free> tree_;

  std::size_t fill(const std::vector<std::uint32_t>& sorted, std::size_t next, std::size_t k)
  {
    if (k < size_) {
      next = fill(sorted, next, 2 * k);
      tree_[k] = sorted[next++];
      next = fill(sorted, next, 2 * k + 1);
    }
    return next;
  }
public:
  static constexpr std::uint32_t not_found = ~std::uint32_t{0};

  explicit eytzinger(const std::vector<std::uint32_t>& sorted)
      : size_(sorted.size() + 1),
        tree_(static_cast<std::uint32_t*>(std::aligned_alloc(64, (size_ * 4 + 63) / 64 * 64)))
  {
    tree_[0] = not_found;   // what a search past the last key ends at
    fill(sorted, 0, 1);
  }

  [[nodiscard]] std::uint32_t lower_bound(std::uint32_t x) const
  {
    std::size_t k = 1;
    while (k < size_) {
      __builtin_prefetch(tree_.get() + 16 * k);   // the line needed four steps from now
      k = 2 * k + (tree_[k] < x);
    }
    k >>= std::countr_one(k) + 1;   // undo the last turns to the right
    return tree_[k];
  }
};

void sizes(benchmark::internal::Benchmark* b)
{
  for (int n = 1 << 8; n <= 1 << 26; n *= 4) b->Arg(n);
}

std::vector<std::uint32_t> queries(std::size_t n)
{
  std::vector<std::uint32_t> q(1 << 16);
  fast_rng rng;
  for (auto& x : q) x = static_cast<std::uint32_t>(rng() % (2 * n));
  return q;
}

void sorted_lower_bound(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const auto keys = sorted_keys(n);
  const auto q = queries(n);
  std::size_t i = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(search_sorted(keys, q[i]));
    i = (i + 1) & (q.size() - 1);
  }
}
BENCHMARK(sorted_lower_bound)->Apply(sizes);

void sorted_branchless(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const auto keys = sorted_keys(n);
  const auto q = queries(n);
  std::size_t i = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(search_branchless(keys, q[i]));
    i = (i + 1) & (q.size() - 1);
  }
}
BENCHMARK(sorted_branchless)->Apply(sizes);

void eytzinger_layout(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const eytzinger tree(sorted_keys(n));
  const auto q = queries(n);
  std::size_t i = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(tree.lower_bound(q[i]));
    i = (i + 1) & (q.size() - 1);
  }
}
BENCHMARK(eytzinger_layout)->Apply(sizes);

// --- a lookup by a small, dense key -----------------------------------------------------
//
// Channel ids are handed out by us: 0, 1, 2, ... The gain of a channel is looked up for
// every sample.

using channel_id = std::uint32_t;

double total_gain(const std::unordered_map<channel_id, double>& gains,
                  const std::vector<channel_id>& samples)
{
  double total = 0;
  for (const channel_id id : samples) total += gains.find(id)->second;
  return total;
}

double total_gain(const std::vector<double>& gains, const std::vector<channel_id>& samples)
{
  double total = 0;
  for (const channel_id id : samples) total += gains[id];
  return total;
}

std::vector<channel_id> make_samples(std::size_t channels)
{
  std::vector<channel_id> samples(1 << 16);
  fast_rng rng;
  for (auto& s : samples) s = static_cast<channel_id>(rng() % channels);
  return samples;
}

void by_key_hash_map(benchmark::State& state)
{
  const auto channels = static_cast<std::size_t>(state.range(0));
  const fragmented_heap heap(24, channels);
  std::unordered_map<channel_id, double> gains;
  for (channel_id id = 0; id < channels; ++id) gains.emplace(id, 1.0 + id);
  const auto samples = make_samples(channels);
  for (auto _ : state) benchmark::DoNotOptimize(total_gain(gains, samples));
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(samples.size()));
}
BENCHMARK(by_key_hash_map)->Arg(64)->Arg(4096)->Arg(1 << 18);

void by_key_vector(benchmark::State& state)
{
  const auto channels = static_cast<std::size_t>(state.range(0));
  std::vector<double> gains(channels);
  for (channel_id id = 0; id < channels; ++id) gains[id] = 1.0 + id;
  const auto samples = make_samples(channels);
  for (auto _ : state) benchmark::DoNotOptimize(total_gain(gains, samples));
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(samples.size()));
}
BENCHMARK(by_key_vector)->Arg(64)->Arg(4096)->Arg(1 << 18);

}  // namespace
