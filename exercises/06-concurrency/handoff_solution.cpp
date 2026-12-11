// Exercise: A hand-off between two threads
// Solution
//
// One producer and one consumer need no lock: each index has exactly one writer.
// The indices sit on separate cache lines, the capacity is a power of two, and each side
// re-reads the other side's index only when its own copy says "full" or "empty".
//
//   taskset -c 6-7 ./handoff_solution
#include "handoff_measure.h"

#include <bit>
#include <memory>
#include <new>

class Channel {
  std::size_t mask_;
  std::unique_ptr<Frame[]> slots_;
  alignas(std::hardware_destructive_interference_size) std::atomic<std::size_t> head_ = 0;  // consumer writes
  std::size_t cached_tail_ = 0;
  alignas(std::hardware_destructive_interference_size) std::atomic<std::size_t> tail_ = 0;  // producer writes
  std::size_t cached_head_ = 0;
public:
  explicit Channel(std::size_t capacity) : mask_(std::bit_ceil(capacity) - 1), slots_(new Frame[mask_ + 1]) {}

  bool try_push(const Frame& frame)  // producer thread only
  {
    const auto tail = tail_.load(std::memory_order_relaxed);
    if (tail - cached_head_ > mask_) {
      cached_head_ = head_.load(std::memory_order_acquire);
      if (tail - cached_head_ > mask_) return false;
    }
    slots_[tail & mask_] = frame;
    tail_.store(tail + 1, std::memory_order_release);
    return true;
  }

  bool try_pop(Frame& frame)  // consumer thread only
  {
    const auto head = head_.load(std::memory_order_relaxed);
    if (head == cached_tail_) {
      cached_tail_ = tail_.load(std::memory_order_acquire);
      if (head == cached_tail_) return false;
    }
    frame = slots_[head & mask_];
    head_.store(head + 1, std::memory_order_release);
    return true;
  }
};

int main() { return measure_handoff<Channel>(); }
