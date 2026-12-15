// Exercise: Statistics that slow everybody down
// Solution
//
// Step 1 replaces the mutex with atomics: no thread ever sleeps, and it still does not scale,
//        because every record() writes the same cache line.
// Step 2 gives every thread its own line. Each counter has one writer, so a load and a store
//        replace the locked fetch_add, and totals() adds the lines up when somebody asks.
//
//   taskset -c 2-5 ./frame_stats_solution
#include "frame_stats_measure.h"

#include <memory>
#include <new>

class AtomicStatistics {
  std::atomic<std::uint64_t> frames_ = 0, bytes_ = 0, largest_ = 0;
public:
  explicit AtomicStatistics(int /*threads*/) {}

  void record(int /*thread*/, std::uint32_t size)
  {
    frames_.fetch_add(1, std::memory_order_relaxed);
    bytes_.fetch_add(size, std::memory_order_relaxed);
    auto largest = largest_.load(std::memory_order_relaxed);
    while (size > largest && !largest_.compare_exchange_weak(largest, size, std::memory_order_relaxed)) {}
  }

  Totals totals() { return {frames_.load(), bytes_.load(), largest_.load()}; }
};

class PerThreadStatistics {
  struct alignas(std::hardware_destructive_interference_size) Slot {
    std::atomic<std::uint64_t> frames = 0, bytes = 0, largest = 0;
  };
  int threads_;
  std::unique_ptr<Slot[]> slots_;
public:
  explicit PerThreadStatistics(int threads) : threads_(threads), slots_(new Slot[static_cast<std::size_t>(threads)]) {}

  void record(int thread, std::uint32_t size)
  {
    Slot& mine = slots_[static_cast<std::size_t>(thread)];  // one writer: no locked instruction needed
    mine.frames.store(mine.frames.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    mine.bytes.store(mine.bytes.load(std::memory_order_relaxed) + size, std::memory_order_relaxed);
    if (size > mine.largest.load(std::memory_order_relaxed)) mine.largest.store(size, std::memory_order_relaxed);
  }

  Totals totals()
  {
    Totals sum{};
    for (int t = 0; t < threads_; ++t) {
      const Slot& slot = slots_[static_cast<std::size_t>(t)];
      sum.frames += slot.frames.load(std::memory_order_relaxed);
      sum.bytes += slot.bytes.load(std::memory_order_relaxed);
      sum.largest = std::max(sum.largest, slot.largest.load(std::memory_order_relaxed));
    }
    return sum;
  }
};

int main()
{
  std::println("step 1: three shared atomics");
  measure_frame_stats<AtomicStatistics>();
  std::println("\nstep 2: one cache line per thread");
  return measure_frame_stats<PerThreadStatistics>();
}
