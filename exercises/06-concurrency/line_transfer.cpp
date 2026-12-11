// What it costs to touch a cache line after another core touched it.
// The main thread times one read or one write of `field`, after a helper on another core
// did nothing, read the field, or wrote it.
//   taskset -c 6-9 ./line_transfer
#include "harness.h"

#include <print>

namespace {

struct alignas(64) Line {
  std::atomic<std::uint64_t> value = 0;
};

enum class Helper { nothing, reads, writes };
enum class Owner { reads, writes };

double measure(Helper helper, Owner owner)
{
  constexpr int rounds = 200'000;
  Line request, done, field;
  std::atomic<bool> stop = false;
  std::vector<std::uint64_t> ticks;
  ticks.reserve(rounds);

  bench::pin_to(0);
  std::jthread other([&] {
    bench::pin_to(1);
    std::uint64_t seen = 0;
    while (!stop.load(std::memory_order_relaxed)) {
      const auto r = request.value.load(std::memory_order_acquire);
      if (r == seen) continue;
      seen = r;
      if (helper == Helper::reads) (void)field.value.load(std::memory_order_relaxed);
      if (helper == Helper::writes) field.value.store(r, std::memory_order_relaxed);
      done.value.store(r, std::memory_order_release);
    }
  });

  std::uint64_t sink = 0;
  for (std::uint64_t round = 1; round <= rounds; ++round) {
    field.value.store(round, std::memory_order_relaxed);  // the line starts Modified in our L1
    request.value.store(round, std::memory_order_release);
    while (done.value.load(std::memory_order_acquire) != round) _mm_pause();
    for (int i = 0; i < 200; ++i) _mm_pause();  // let the helper's traffic settle
    unsigned aux;
    _mm_lfence();
    const auto start = __rdtsc();
    if (owner == Owner::reads)
      sink += field.value.load(std::memory_order_relaxed);
    else
      sink += field.value.exchange(round, std::memory_order_relaxed);  // a plain store would only reach the
                                                                       // store buffer; xchg waits for the line
    const auto end = __rdtscp(&aux);
    _mm_lfence();
    ticks.push_back(end - start);
  }
  stop = true;
  if (sink == 0) std::println("?");
  return static_cast<double>(bench::quantile(ticks, 0.5)) / bench::tsc_ticks_per_ns();
}

}  // namespace

int main()
{
  const double baseline_read = measure(Helper::nothing, Owner::reads);
  const double baseline_write = measure(Helper::nothing, Owner::writes);
  std::println("median, ns over the baseline (the timer itself: read {:.1f} ns, write {:.1f} ns)", baseline_read,
               baseline_write);
  std::println("{:>22} | {:>10} | {:>10}", "the other core", "we read", "we write");
  const char* names[] = {"did nothing", "read the line", "wrote the line"};
  for (const auto helper : {Helper::nothing, Helper::reads, Helper::writes})
    std::println("{:>22} | {:10.1f} | {:10.1f}", names[static_cast<int>(helper)],
                 measure(helper, Owner::reads) - baseline_read, measure(helper, Owner::writes) - baseline_write);
}
