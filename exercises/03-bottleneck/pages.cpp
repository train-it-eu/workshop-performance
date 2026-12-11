// The TLB is a cache too: the same random traversal of 1 GiB on 4 KiB pages and on 2 MiB pages.
//
// Linux only. The other benchmarks of this chapter ask for huge pages, to keep the TLB out of
// their results; this one shows what it costs. With 4 KiB pages the ring spans 262 144 pages, far
// more than the TLB can remember, so most steps need a page walk on top of the cache miss.
// With 2 MiB pages it spans 512.

#include "ring.h"
#include <benchmark/benchmark.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <sys/mman.h>

constexpr std::size_t bytes = std::size_t{1} << 30;
constexpr std::size_t steps = std::size_t{1} << 22;

struct free_deleter {
  void operator()(void* p) const { std::free(p); }
};

void chase_pages(benchmark::State& state)
{
  const bool huge = state.range(0) != 0;
  std::unique_ptr<void, free_deleter> memory{std::aligned_alloc(std::size_t{2} << 20, bytes)};
  // The advice has to be given before the memory is touched for the first time.
  ::madvise(memory.get(), bytes, huge ? MADV_HUGEPAGE : MADV_NOHUGEPAGE);
  const std::span<node> ring{static_cast<node*>(memory.get()), bytes / sizeof(node)};
  {
    const auto source = random_ring(ring.size());
    std::memcpy(static_cast<void*>(ring.data()), source.data(), bytes);
  }
  for (auto _ : state) {
    std::uint64_t at = 0;
    for (std::size_t i = 0; i < steps; ++i) at = ring[at].next;
    benchmark::DoNotOptimize(at);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(steps));
}
BENCHMARK(chase_pages)->ArgName("huge")->Arg(0)->Arg(1)->Unit(benchmark::kMillisecond);
