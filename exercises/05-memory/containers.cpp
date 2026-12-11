// Chapter 5, containers by memory behaviour: iteration, lookup and insertion over the size,
// on a fresh heap and on a heap that has been in use for a while.
//
// Arguments: the number of elements, and 1 to fragment the heap first.

#include "common.h"
#include "flat_hash_map.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

using key = std::uint64_t;

// the bytes one node of each node-based container asks malloc for (libstdc++)
constexpr std::size_t list_node = 24;        // next, prev, value
constexpr std::size_t set_node = 40;         // colour, parent, left, right, value
constexpr std::size_t map_node = 48;         // ... key, value
constexpr std::size_t hash_set_node = 16;    // next, value
constexpr std::size_t hash_map_node = 24;    // next, key, value

std::vector<key> random_keys(std::size_t n)
{
  std::vector<key> keys(n);
  fast_rng rng(7);
  for (auto& k : keys) k = rng() >> 1;   // never the "empty" marker of flat_hash_map
  return keys;
}

void sizes(benchmark::internal::Benchmark* b)
{
  for (const int fragmented : {0, 1})
    for (int n = 1 << 6; n <= 1 << 22; n *= 4) b->Args({n, fragmented});
}

void sizes_fragmented(benchmark::internal::Benchmark* b)
{
  for (int n = 1 << 6; n <= 1 << 22; n *= 4) b->Args({n, 1});
}

template<typename Heap>
struct maybe {
  std::optional<Heap> heap;
  maybe(benchmark::State& state, std::size_t node_bytes)
  {
    if (state.range(1) != 0) heap.emplace(node_bytes, static_cast<std::size_t>(state.range(0)));
  }
};

// --- iteration ------------------------------------------------------------------------

template<typename Container, std::size_t NodeBytes>
void iterate(benchmark::State& state)
{
  const auto keys = random_keys(static_cast<std::size_t>(state.range(0)));
  const maybe<fragmented_heap> heap(state, NodeBytes);
  const Container c(keys.begin(), keys.end());
  for (auto _ : state) {
    std::uint64_t total = 0;
    for (const key k : c) total += k;
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(iterate<std::vector<key>, 0>)->Apply(sizes);
BENCHMARK(iterate<std::deque<key>, 0>)->Apply(sizes);
BENCHMARK(iterate<std::list<key>, list_node>)->Apply(sizes);
BENCHMARK(iterate<std::set<key>, set_node>)->Apply(sizes);
BENCHMARK(iterate<std::unordered_set<key>, hash_set_node>)->Apply(sizes);

// --- lookup ---------------------------------------------------------------------------

template<typename Map>
Map make_map(const std::vector<key>& keys)
{
  Map m;
  for (const key k : keys) m.emplace(k, k);
  return m;
}

template<>
std::flat_map<key, key> make_map<std::flat_map<key, key>>(const std::vector<key>& keys)
{
  std::vector<std::pair<key, key>> pairs;
  for (const key k : keys) pairs.emplace_back(k, k);
  return {pairs.begin(), pairs.end()};   // sorts once: inserting one by one is quadratic
}

template<>
flat_hash_map make_map<flat_hash_map>(const std::vector<key>& keys)
{
  flat_hash_map m;
  for (const key k : keys) m.insert(k, k);
  return m;
}

template<typename Map>
std::uint64_t value_of(const Map& m, key k)
{
  return m.find(k)->second;
}

std::uint64_t value_of(const flat_hash_map& m, key k) { return *m.find(k); }

template<typename Map, std::size_t NodeBytes>
void lookup(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const auto keys = random_keys(n);
  const maybe<fragmented_heap> heap(state, NodeBytes);
  const Map m = make_map<Map>(keys);
  const auto order = shuffled_indices(n);
  std::size_t i = 0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(value_of(m, keys[order[i]]));
    if (++i == n) i = 0;
  }
}
BENCHMARK(lookup<std::map<key, key>, map_node>)->Apply(sizes);
BENCHMARK(lookup<std::unordered_map<key, key>, hash_map_node>)->Apply(sizes);
BENCHMARK(lookup<std::flat_map<key, key>, 0>)->Apply(sizes_fragmented);
BENCHMARK(lookup<flat_hash_map, 0>)->Apply(sizes_fragmented);

// --- insertion: building a container of n elements, time per element ---------------------

template<typename Container>
void insert_all(Container& c, const std::vector<key>& keys)
{
  for (const key k : keys) c.insert(c.end(), k);
}

void insert_all(flat_hash_map& c, const std::vector<key>& keys)
{
  for (const key k : keys) c.insert(k, k);
}

template<typename Container>
void reserve(Container&, std::size_t) {}
void reserve(std::vector<key>& c, std::size_t n) { c.reserve(n); }
void reserve(std::unordered_set<key>& c, std::size_t n) { c.reserve(n); }

template<typename Container, std::size_t NodeBytes, bool Reserve>
void build(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const auto keys = random_keys(n);
  const maybe<fragmented_heap> heap(state, NodeBytes);
  for (auto _ : state) {
    Container c;
    if (Reserve) reserve(c, n);
    insert_all(c, keys);
    benchmark::DoNotOptimize(&c);
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}

void build_sizes(benchmark::internal::Benchmark* b)
{
  for (int n = 1 << 6; n <= 1 << 20; n *= 4) b->Args({n, 1});
}

void small_build_sizes(benchmark::internal::Benchmark* b)
{
  for (int n = 1 << 6; n <= 1 << 16; n *= 4) b->Args({n, 1});
}

BENCHMARK(build<std::vector<key>, 0, false>)->Apply(build_sizes);
BENCHMARK(build<std::vector<key>, 0, true>)->Apply(build_sizes);
BENCHMARK(build<std::deque<key>, 0, false>)->Apply(build_sizes);
BENCHMARK(build<std::list<key>, list_node, false>)->Apply(build_sizes);
BENCHMARK(build<std::set<key>, set_node, false>)->Apply(build_sizes);
BENCHMARK(build<std::unordered_set<key>, hash_set_node, false>)->Apply(build_sizes);
BENCHMARK(build<std::unordered_set<key>, hash_set_node, true>)->Apply(build_sizes);
BENCHMARK(build<flat_hash_map, 0, false>)->Apply(build_sizes);

// a sorted vector kept sorted on every insertion: every insert moves half of the elements
void build_flat_set(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  const auto keys = random_keys(n);
  for (auto _ : state) {
    std::flat_set<key> c;
    for (const key k : keys) c.insert(k);
    benchmark::DoNotOptimize(&c);
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(build_flat_set)->Apply(small_build_sizes);

}  // namespace
