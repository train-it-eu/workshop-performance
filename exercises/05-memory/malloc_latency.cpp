// Chapter 5: what does one call to malloc() or free() cost? Not one number: a distribution.
//
// Every single call is timed with the CPU's timestamp counter, in four situations, and the
// percentiles are printed. Run it again with another allocator preloaded:
//
//   taskset -c 5 ./malloc_latency
//   LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libjemalloc.so.2 taskset -c 5 ./malloc_latency

#include "common.h"
#include "pool.h"
#include <x86intrin.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <string_view>
#include <vector>

namespace {

double ns_per_tick()
{
  const auto t0 = std::chrono::steady_clock::now();
  const std::uint64_t c0 = __rdtsc();
  while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(200)) {}
  const std::uint64_t c1 = __rdtsc();
  const auto t1 = std::chrono::steady_clock::now();
  return std::chrono::duration<double, std::nano>(t1 - t0).count() / static_cast<double>(c1 - c0);
}

// rdtsc; lfence: the counter is read after everything before it has finished
inline std::uint64_t ticks()
{
  _mm_lfence();
  const std::uint64_t t = __rdtsc();
  _mm_lfence();
  return t;
}

std::uint64_t timer_overhead()
{
  std::vector<std::uint64_t> samples(100'000);
  for (auto& s : samples) {
    const std::uint64_t t0 = ticks();
    s = ticks() - t0;
  }
  std::ranges::sort(samples);
  return samples[samples.size() / 2];
}

void report(std::string_view what, std::vector<std::uint64_t>& samples, double scale, std::uint64_t overhead)
{
  std::ranges::sort(samples);
  const auto at = [&](double q) {
    const auto i = static_cast<std::size_t>(q * static_cast<double>(samples.size() - 1));
    const std::uint64_t t = samples[i] > overhead ? samples[i] - overhead : 0;
    return static_cast<double>(t) * scale;
  };
  std::println("{:34} {:8.0f} {:8.0f} {:8.0f} {:8.0f} {:9.0f} {:10.0f}", what, at(0.5), at(0.9), at(0.99),
               at(0.999), at(0.9999), at(1.0));
}

// The compiler removes a malloc() whose result nobody can see: make the pointer escape.
inline void escape(void* p) { asm volatile("" : : "g"(p) : "memory"); }

std::size_t random_size(fast_rng& rng) { return 16 + rng() % 497; }   // 16 .. 512 bytes

}  // namespace

int main()
{
  const double scale = ns_per_tick();
  const std::uint64_t overhead = timer_overhead();
  constexpr std::size_t calls = 1'000'000;
  std::vector<std::uint64_t> malloc_times(calls), free_times(calls);
  fast_rng rng;

  std::println("{:34} {:>8} {:>8} {:>8} {:>8} {:>9} {:>10}   [ns]", "", "p50", "p90", "p99", "p99.9",
               "p99.99", "max");

  // 1. A large block: the allocator asks the kernel for it, and gives it back.
  //    (64 MiB is above the 32 MiB cap of glibc's sliding mmap threshold.)
  {
    constexpr std::size_t large_calls = 10'000;
    std::vector<std::uint64_t> malloc_times(large_calls), free_times(large_calls);
    for (std::size_t i = 0; i < large_calls; ++i) {
      const std::uint64_t t0 = ticks();
      void* p = std::malloc(std::size_t{64} << 20);
      *static_cast<char*>(p) = 1;
      escape(p);
      const std::uint64_t t1 = ticks();
      std::free(p);
      const std::uint64_t t2 = ticks();
      malloc_times[i] = t1 - t0;
      free_times[i] = t2 - t1;
    }
    report("malloc + first write, 64 MiB", malloc_times, scale, overhead);
    report("free", free_times, scale, overhead);
  }

  // 2. The same size, freed right away: the block comes back from the thread's own cache.
  for (std::size_t i = 0; i < calls; ++i) {
    const std::uint64_t t0 = ticks();
    void* p = std::malloc(64);
    escape(p);
    const std::uint64_t t1 = ticks();
    const std::uint64_t t2 = ticks();
    std::free(p);
    const std::uint64_t t3 = ticks();
    malloc_times[i] = t1 - t0;
    free_times[i] = t3 - t2;
  }
  report("malloc, 64 bytes, recycled", malloc_times, scale, overhead);
  report("free", free_times, scale, overhead);

  // 3. A program in a steady state: 100 000 live blocks of mixed sizes, one replaced at a time.
  {
    std::vector<void*> live(100'000);
    for (auto& p : live) p = std::malloc(random_size(rng));
    for (std::size_t i = 0; i < calls; ++i) {
      void*& slot = live[rng() % live.size()];
      const std::size_t size = random_size(rng);
      const std::uint64_t t0 = ticks();
      std::free(slot);
      const std::uint64_t t1 = ticks();
      slot = std::malloc(size);
      const std::uint64_t t2 = ticks();
      *static_cast<char*>(slot) = 1;
      free_times[i] = t1 - t0;
      malloc_times[i] = t2 - t1;
    }
    report("malloc, 16-512 bytes, steady state", malloc_times, scale, overhead);
    report("free", free_times, scale, overhead);
    for (void* p : live) std::free(p);
  }

  // 3b. The same steady state for one size, from malloc and from a fixed-size pool.
  {
    struct message {
      char bytes[64];
    };
    std::vector<message*> live(100'000);
    for (auto& p : live) p = static_cast<message*>(std::malloc(sizeof(message)));
    for (std::size_t i = 0; i < calls; ++i) {
      message*& slot = live[rng() % live.size()];
      const std::uint64_t t0 = ticks();
      std::free(slot);
      const std::uint64_t t1 = ticks();
      slot = static_cast<message*>(std::malloc(sizeof(message)));
      escape(slot);
      const std::uint64_t t2 = ticks();
      free_times[i] = t1 - t0;
      malloc_times[i] = t2 - t1;
    }
    report("malloc, 64 bytes, steady state", malloc_times, scale, overhead);
    report("free", free_times, scale, overhead);
    for (message* p : live) std::free(p);

    pool<message> messages(100'000);
    for (auto& p : live) p = messages.create();
    for (std::size_t i = 0; i < calls; ++i) {
      message*& slot = live[rng() % live.size()];
      const std::uint64_t t0 = ticks();
      messages.destroy(slot);
      const std::uint64_t t1 = ticks();
      slot = messages.create();
      escape(slot);
      const std::uint64_t t2 = ticks();
      free_times[i] = t1 - t0;
      malloc_times[i] = t2 - t1;
    }
    report("pool, 64 bytes, steady state", malloc_times, scale, overhead);
    report("destroy", free_times, scale, overhead);
  }

  // 4. A program that grows: nothing is freed, so the heap has to be extended.
  {
    std::vector<void*> live(calls);
    for (std::size_t i = 0; i < calls; ++i) {
      const std::size_t size = random_size(rng);
      const std::uint64_t t0 = ticks();
      live[i] = std::malloc(size);
      *static_cast<char*>(live[i]) = 1;   // the first write may be a page fault
      const std::uint64_t t1 = ticks();
      malloc_times[i] = t1 - t0;
    }
    report("malloc + first write, growing", malloc_times, scale, overhead);
    for (void* p : live) std::free(p);
  }
}
