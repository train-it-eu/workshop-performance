// Chapter 5: pages, the TLB and page faults.

#include "common.h"
#include <benchmark/benchmark.h>
#include <sys/mman.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace {

constexpr std::size_t huge_page = std::size_t{2} << 20;

// An anonymous mapping, aligned to 2 MiB, optionally backed by transparent huge pages.
class region {
  void* base_;
  std::size_t bytes_;
public:
  region(std::size_t bytes, bool huge, int extra_flags = 0) : bytes_(bytes + huge_page)
  {
    base_ = mmap(nullptr, bytes_, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | extra_flags, -1, 0);
    if (base_ == MAP_FAILED) throw std::runtime_error("mmap");
    madvise(data(), bytes, huge ? MADV_HUGEPAGE : MADV_NOHUGEPAGE);
  }
  region(const region&) = delete;
  region& operator=(const region&) = delete;
  ~region() { munmap(base_, bytes_); }

  [[nodiscard]] std::byte* data() const
  {
    const auto address = reinterpret_cast<std::uintptr_t>(base_);
    return reinterpret_cast<std::byte*>((address + huge_page - 1) & ~(huge_page - 1));
  }
};

// --- TLB reach: random reads from a table of 64-bit values -------------------------------

void random_reads(benchmark::State& state)
{
  const auto bytes = static_cast<std::size_t>(state.range(0)) << 20;
  const bool huge = state.range(1) != 0;
  const region memory(bytes, huge);
  auto* table = reinterpret_cast<std::uint64_t*>(memory.data());
  const std::size_t n = bytes / sizeof(std::uint64_t);
  for (std::size_t i = 0; i < n; ++i) table[i] = i;   // also faults every page in

  fast_rng rng;
  std::uint64_t total = 0;
  for (auto _ : state) total += table[rng() & (n - 1)];
  benchmark::DoNotOptimize(total);
}
BENCHMARK(random_reads)->ArgsProduct({{1, 16, 256, 2048}, {0, 1}});

// --- page faults: the first write to every page of a new mapping -------------------------

void first_touch(benchmark::State& state)
{
  const auto bytes = static_cast<std::size_t>(state.range(0)) << 20;
  const bool huge = state.range(1) != 0;
  for (auto _ : state) {
    const region memory(bytes, huge);
    std::byte* p = memory.data();
    for (std::size_t i = 0; i < bytes; i += 4096) p[i] = std::byte{1};
    benchmark::DoNotOptimize(p);
  }
  state.counters["ns/4KiB"] =
    benchmark::Counter(static_cast<double>(bytes / 4096), benchmark::Counter::kIsIterationInvariantRate |
                                                            benchmark::Counter::kInvert);
}
BENCHMARK(first_touch)->Args({256, 0})->Args({256, 1})->Unit(benchmark::kMillisecond);

// the second write to the same pages: the cost of the loop without the faults
void second_touch(benchmark::State& state)
{
  const auto bytes = static_cast<std::size_t>(state.range(0)) << 20;
  const region memory(bytes, false);
  std::byte* p = memory.data();
  std::memset(p, 0, bytes);
  for (auto _ : state) {
    for (std::size_t i = 0; i < bytes; i += 4096) p[i] = std::byte{1};
    benchmark::DoNotOptimize(p);
  }
  state.counters["ns/4KiB"] =
    benchmark::Counter(static_cast<double>(bytes / 4096), benchmark::Counter::kIsIterationInvariantRate |
                                                            benchmark::Counter::kInvert);
}
BENCHMARK(second_touch)->Arg(256)->Unit(benchmark::kMillisecond);

// MAP_POPULATE: the kernel faults everything in during the mmap() call, in one go
void populate(benchmark::State& state)
{
  const auto bytes = static_cast<std::size_t>(state.range(0)) << 20;
  for (auto _ : state) {
    const region memory(bytes, false, MAP_POPULATE);
    benchmark::DoNotOptimize(memory.data());
  }
  state.counters["ns/4KiB"] =
    benchmark::Counter(static_cast<double>((bytes + huge_page) / 4096),
                       benchmark::Counter::kIsIterationInvariantRate | benchmark::Counter::kInvert);
}
BENCHMARK(populate)->Arg(256)->Unit(benchmark::kMillisecond);

// --- what the first use of a fresh buffer costs ------------------------------------------

constexpr std::size_t buffer_bytes = std::size_t{64} << 20;

void fill(std::byte* p, std::size_t n) { std::memset(p, 0x5a, n); }

// a new buffer for every message: every page is faulted in again, every time
void fresh_buffer(benchmark::State& state)
{
  for (auto _ : state) {
    auto* p = static_cast<std::byte*>(std::malloc(buffer_bytes));
    fill(p, buffer_bytes);
    benchmark::DoNotOptimize(p);
    std::free(p);
  }
  state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(buffer_bytes));
}
BENCHMARK(fresh_buffer)->Unit(benchmark::kMillisecond);

// one buffer, allocated and touched before the measurement starts
void reused_buffer(benchmark::State& state)
{
  std::vector<std::byte> buffer(buffer_bytes);
  for (auto _ : state) {
    fill(buffer.data(), buffer_bytes);
    benchmark::DoNotOptimize(buffer.data());
  }
  state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(buffer_bytes));
}
BENCHMARK(reused_buffer)->Unit(benchmark::kMillisecond);

}  // namespace
