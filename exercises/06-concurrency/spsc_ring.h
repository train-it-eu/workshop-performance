// Single-producer single-consumer ring buffers, in the steps the slides take.
#pragma once

#include <atomic>
#include <bit>
#include <cstddef>
#include <memory>

// Step 0: the first draft. `++` on an atomic is a sequentially consistent read-modify-write
// (a `lock add` on x86), although only one thread ever writes each index.
template<typename T>
class RingIncrement {
  std::size_t capacity_;
  std::unique_ptr<T[]> slots_;
  std::atomic<std::size_t> head_ = 0;  // messages read: written by the consumer
  std::atomic<std::size_t> tail_ = 0;  // messages written: written by the producer
public:
  explicit RingIncrement(std::size_t capacity) : capacity_(capacity), slots_(new T[capacity]) {}

  bool try_push(const T& value)
  {
    if (tail_ - head_ == capacity_) return false;  // full
    slots_[tail_ % capacity_] = value;
    ++tail_;
    return true;
  }

  bool try_pop(T& value)
  {
    if (head_ == tail_) return false;  // empty
    value = slots_[head_ % capacity_];
    ++head_;
    return true;
  }
};

// Step 1: correct, and slow. The two indices share a cache line, and every operation reads both.
template<typename T>
class RingBasic {
  std::size_t capacity_;
  std::unique_ptr<T[]> slots_;
  std::atomic<std::size_t> head_ = 0;  // next slot to read: written by the consumer
  std::atomic<std::size_t> tail_ = 0;  // next slot to write: written by the producer
public:
  explicit RingBasic(std::size_t capacity) : capacity_(capacity + 1), slots_(new T[capacity + 1]) {}

  bool try_push(const T& value)
  {
    const auto tail = tail_.load(std::memory_order_relaxed);
    const auto next = (tail + 1) % capacity_;
    if (next == head_.load(std::memory_order_acquire)) return false;  // full
    slots_[tail] = value;
    tail_.store(next, std::memory_order_release);
    return true;
  }

  bool try_pop(T& value)
  {
    const auto head = head_.load(std::memory_order_relaxed);
    if (head == tail_.load(std::memory_order_acquire)) return false;  // empty
    value = slots_[head];
    head_.store((head + 1) % capacity_, std::memory_order_release);
    return true;
  }
};

// Step 2: every index on its own cache line, and a power-of-two capacity so that the position
// is a mask and the indices never wrap.
template<typename T>
class RingPadded {
  std::size_t mask_;
  std::unique_ptr<T[]> slots_;
  alignas(64) std::atomic<std::size_t> head_ = 0;
  alignas(64) std::atomic<std::size_t> tail_ = 0;
public:
  explicit RingPadded(std::size_t capacity) : mask_(std::bit_ceil(capacity) - 1), slots_(new T[mask_ + 1]) {}

  bool try_push(const T& value)
  {
    const auto tail = tail_.load(std::memory_order_relaxed);
    if (tail - head_.load(std::memory_order_acquire) > mask_) return false;
    slots_[tail & mask_] = value;
    tail_.store(tail + 1, std::memory_order_release);
    return true;
  }

  bool try_pop(T& value)
  {
    const auto head = head_.load(std::memory_order_relaxed);
    if (head == tail_.load(std::memory_order_acquire)) return false;
    value = slots_[head & mask_];
    head_.store(head + 1, std::memory_order_release);
    return true;
  }
};

// Step 3: each side keeps a private copy of the other side's index, and refreshes it only when
// the copy says "full" or "empty".
template<typename T>
class RingCached {
  std::size_t mask_;
  std::unique_ptr<T[]> slots_;
  alignas(64) std::atomic<std::size_t> head_ = 0;  // consumer's line
  std::size_t cached_tail_ = 0;
  alignas(64) std::atomic<std::size_t> tail_ = 0;  // producer's line
  std::size_t cached_head_ = 0;
public:
  explicit RingCached(std::size_t capacity) : mask_(std::bit_ceil(capacity) - 1), slots_(new T[mask_ + 1]) {}

  bool try_push(const T& value)
  {
    const auto tail = tail_.load(std::memory_order_relaxed);
    if (tail - cached_head_ > mask_) {
      cached_head_ = head_.load(std::memory_order_acquire);
      if (tail - cached_head_ > mask_) return false;
    }
    slots_[tail & mask_] = value;
    tail_.store(tail + 1, std::memory_order_release);
    return true;
  }

  bool try_pop(T& value)
  {
    const auto head = head_.load(std::memory_order_relaxed);
    if (head == cached_tail_) {
      cached_tail_ = tail_.load(std::memory_order_acquire);
      if (head == cached_tail_) return false;
    }
    value = slots_[head & mask_];
    head_.store(head + 1, std::memory_order_release);
    return true;
  }
};
