// What a write to a shared cache line costs: N threads, each incrementing a counter.
//   taskset -c 6-9 ./sharing [layout] [threads]
// layout: shared, adjacent, padded64, padded128 or local runs only that column (for `perf c2c`);
//   all (the default) runs all five. threads: only that many threads (default: 1, 2, ..., the
//   CPUs taskset allows).
#include "harness.h"

#include <cstdlib>
#include <format>
#include <memory>
#include <new>
#include <print>
#include <string_view>

namespace {

constexpr std::uint64_t increments = 20'000'000;  // per thread

struct Adjacent {
  std::atomic<std::uint64_t> value = 0;
};
struct alignas(64) Padded64 {
  std::atomic<std::uint64_t> value = 0;
};
struct alignas(128) Padded128 {
  std::atomic<std::uint64_t> value = 0;
};

// Every thread increments the same counter.
double one_shared(int threads)
{
  Padded64 counter;
  return bench::run_threads(threads, [&](int) {
           for (std::uint64_t i = 0; i < increments; ++i) counter.value.fetch_add(1, std::memory_order_relaxed);
         })
    .count();
}

// Every thread increments its own counter; Counter decides how far apart they are.
template<typename Counter>
double one_each(int threads)
{
  const auto counters = std::make_unique<Counter[]>(static_cast<std::size_t>(threads));
  return bench::run_threads(threads, [&](int t) {
           auto& mine = counters[static_cast<std::size_t>(t)].value;
           for (std::uint64_t i = 0; i < increments; ++i) mine.fetch_add(1, std::memory_order_relaxed);
         })
    .count();
}

// Every thread counts in a local variable and publishes once.
double local_then_publish(int threads)
{
  const auto counters = std::make_unique<Adjacent[]>(static_cast<std::size_t>(threads));
  return bench::run_threads(threads, [&](int t) {
           std::atomic<std::uint64_t> local = 0;  // the same instruction, on a line nobody else touches
           for (std::uint64_t i = 0; i < increments; ++i) local.fetch_add(1, std::memory_order_relaxed);
           counters[static_cast<std::size_t>(t)].value.store(local.load());
         })
    .count();
}

}  // namespace

int main(int argc, char** argv)
{
  const std::string_view layout = argc > 1 ? argv[1] : "all";
  constexpr std::string_view layouts[] = {"shared", "adjacent", "padded64", "padded128", "local"};
  if (layout != "all" && std::ranges::find(layouts, layout) == std::end(layouts)) {
    std::println(stderr, "layout: all, shared, adjacent, padded64, padded128 or local");
    return 1;
  }
  const int max_threads = static_cast<int>(bench::allowed_cpus().size());
  const int first = argc > 2 ? std::atoi(argv[2]) : 1;
  const int last = argc > 2 ? first : max_threads;

  std::println("std::hardware_destructive_interference_size = {}", std::hardware_destructive_interference_size);
  std::println("ns per increment, per thread");
  std::println("{:>7} | {:>10} | {:>10} | {:>10} | {:>10} | {:>10}", "threads", "one shared", "adjacent", "alignas 64",
               "alignas 128", "local");
  for (int threads = first; threads <= last; ++threads) {
    const auto ns = [&](std::string_view name, auto run) {
      if (layout != "all" && layout != name) return std::format("{:>10}", "-");
      return std::format("{:10.2f}", bench::best_of(5, [&] { return run(threads); }) / increments * 1e9);
    };
    std::println("{:7} | {} | {} | {} | {} | {}", threads, ns("shared", one_shared), ns("adjacent", one_each<Adjacent>),
                 ns("padded64", one_each<Padded64>), ns("padded128", one_each<Padded128>),
                 ns("local", local_then_publish));
  }
}
