// Chapter 5: which standard algorithms ask for memory? Count the calls to operator new.

#include <algorithm>
#include <cstdlib>
#include <new>
#include <numeric>
#include <print>
#include <random>
#include <vector>

namespace {
std::size_t allocations = 0;
std::size_t bytes = 0;
}  // namespace

void* operator new(std::size_t n)
{
  ++allocations;
  bytes += n;
  if (void* p = std::malloc(n)) return p;
  throw std::bad_alloc{};
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept
{
  ++allocations;
  bytes += n;
  return std::malloc(n);
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

namespace {

template<typename F>
void measure(const char* name, F&& algorithm)
{
  std::vector<int> v(100'000);
  std::iota(v.begin(), v.end(), 0);
  std::mt19937 rng(42);
  std::shuffle(v.begin(), v.begin() + 50'000, rng);
  std::sort(v.begin(), v.begin() + 50'000);   // two sorted halves, for inplace_merge
  std::shuffle(v.begin() + 50'000, v.end(), rng);
  std::sort(v.begin() + 50'000, v.end());
  if (name[0] != 'i') std::shuffle(v.begin(), v.end(), rng);
  allocations = bytes = 0;
  algorithm(v);
  std::println("{:22} {:3} allocation(s) {:9} bytes", name, allocations, bytes);
}

}  // namespace

int main()
{
  std::println("100 000 ints = 400 000 bytes");
  measure("sort", [](auto& v) { std::sort(v.begin(), v.end()); });
  measure("stable_sort", [](auto& v) { std::stable_sort(v.begin(), v.end()); });
  measure("partition", [](auto& v) { std::partition(v.begin(), v.end(), [](int x) { return x % 2 == 0; }); });
  measure("stable_partition",
          [](auto& v) { std::stable_partition(v.begin(), v.end(), [](int x) { return x % 2 == 0; }); });
  measure("inplace_merge", [](auto& v) { std::inplace_merge(v.begin(), v.begin() + 50'000, v.end()); });
  measure("nth_element", [](auto& v) { std::nth_element(v.begin(), v.begin() + 50'000, v.end()); });
  measure("rotate", [](auto& v) { std::rotate(v.begin(), v.begin() + 1234, v.end()); });
}
