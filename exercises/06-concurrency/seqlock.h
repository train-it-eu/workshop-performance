// A sequence lock: one writer that never waits, readers that retry.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <type_traits>

// The textbook version. It works on every mainstream compiler today, and it is a data race:
// the reader copies `value_` while the writer may be writing it.
template<typename T>
  requires std::is_trivially_copyable_v<T>
class SeqLockTextbook {
  std::atomic<std::uint32_t> sequence_ = 0;  // odd: a write is in progress
  T value_{};
public:
  void store(const T& value)  // one writer only
  {
    const auto sequence = sequence_.load();
    sequence_.store(sequence + 1);
    value_ = value;
    sequence_.store(sequence + 2);
  }

  T load() const
  {
    T copy;
    std::uint32_t before, after;
    do {
      before = sequence_.load();
      copy = value_;  // may be torn: thrown away below
      after = sequence_.load();
    } while (before != after || (before & 1));
    return copy;
  }
};

// The same algorithm with the payload stored as atomic words. A torn copy is still possible and
// still thrown away, but no access is a data race. The release/acquire pairs on the words are what
// lets the reader's second look at the sequence number see the write that tore its copy.
template<typename T>
  requires std::is_trivially_copyable_v<T> && (sizeof(T) % sizeof(std::uint64_t) == 0)
class SeqLock {
  static constexpr std::size_t words = sizeof(T) / sizeof(std::uint64_t);
  std::atomic<std::uint32_t> sequence_ = 0;
  std::array<std::atomic<std::uint64_t>, words> value_{};
public:
  void store(const T& value)  // one writer only
  {
    const auto sequence = sequence_.load(std::memory_order_relaxed);
    sequence_.store(sequence + 1, std::memory_order_relaxed);
    for (std::size_t i = 0; i < words; ++i) {
      std::uint64_t word;
      std::memcpy(&word, reinterpret_cast<const char*>(&value) + i * sizeof(word), sizeof(word));
      value_[i].store(word, std::memory_order_release);
    }
    sequence_.store(sequence + 2, std::memory_order_release);
  }

  T load() const
  {
    T copy;
    std::uint32_t before, after;
    do {
      before = sequence_.load(std::memory_order_acquire);
      for (std::size_t i = 0; i < words; ++i) {
        const std::uint64_t word = value_[i].load(std::memory_order_acquire);
        std::memcpy(reinterpret_cast<char*>(&copy) + i * sizeof(word), &word, sizeof(word));
      }
      after = sequence_.load(std::memory_order_relaxed);
    } while (before != after || (before & 1));
    return copy;
  }
};
