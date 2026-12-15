// Order book side: find a price level and update it. Gross (CppCon 2024): updates cluster at the top.
#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

struct level {
  std::int64_t price;
  std::int64_t volume;
};

constexpr int levels = 1000;
constexpr std::size_t queries = 1 << 20;

// asks: descending price, the best (lowest) price at the END of the vector
std::vector<level> make_book()
{
  std::vector<level> v(levels);
  for (int i = 0; i < levels; ++i) v[i] = {10'000 + (levels - 1 - i), 100};
  return v;
}

std::vector<std::int64_t> make_queries(bool top_heavy)
{
  std::mt19937_64 gen(42);
  std::geometric_distribution<int> near_top(0.2);  // mean depth 4
  std::uniform_int_distribution<int> anywhere(0, levels - 1);
  std::vector<std::int64_t> q(queries);
  for (auto& p : q) {
    const int depth = top_heavy ? std::min(near_top(gen), levels - 1) : anywhere(gen);
    p = 10'000 + depth;
  }
  return q;
}

level* find_binary(std::vector<level>& book, std::int64_t price)
{
  auto it = std::lower_bound(book.begin(), book.end(), price,
                             [](const level& l, std::int64_t p) { return l.price > p; });
  return &*it;
}

// the same search as find_binary, with arithmetic instead of a jump (search.cpp's search_branchless)
level* find_branchless(std::vector<level>& book, std::int64_t price)
{
  level* base = book.data();
  std::size_t n = book.size();
  while (n > 1) {
    const std::size_t half = n / 2;
    base += (base[half - 1].price > price) * half;
    n -= half;
  }
  return base;
}

level* find_linear(std::vector<level>& book, std::int64_t price)
{
  auto it = std::find_if(book.rbegin(), book.rend(),
                         [price](const level& l) { return l.price >= price; });
  return &*it;
}

template<auto Find>
void update(benchmark::State& state)
{
  auto book = make_book();
  const auto q = make_queries(state.range(0));
  std::size_t i = 0;
  for (auto _ : state) {
    Find(book, q[i])->volume += 1;
    i = (i + 1) & (queries - 1);
  }
  benchmark::DoNotOptimize(book.data());
  state.SetLabel(state.range(0) ? "top of book" : "uniform");
}
BENCHMARK(update<find_binary>)->ArgName("top_heavy")->Arg(1)->Arg(0);
BENCHMARK(update<find_branchless>)->ArgName("top_heavy")->Arg(1)->Arg(0);
BENCHMARK(update<find_linear>)->ArgName("top_heavy")->Arg(1)->Arg(0);
