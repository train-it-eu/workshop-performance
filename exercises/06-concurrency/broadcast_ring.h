// One producer broadcasting to any number of consumers that it never waits for.
// Every slot is a small sequence lock; a consumer that falls a whole lap behind is told so.
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <type_traits>

template<typename T>
  requires std::is_trivially_copyable_v<T> && (sizeof(T) % sizeof(std::uint64_t) == 0)
class BroadcastRing {
  static constexpr std::size_t words = sizeof(T) / sizeof(std::uint64_t);
  struct Slot {
    std::atomic<std::uint64_t> version = 0;  // 2n+1: message n is being written; 2n+2: message n is here
    std::array<std::atomic<std::uint64_t>, words> value{};
  };
  std::size_t mask_;
  std::unique_ptr<Slot[]> slots_;
  alignas(64) std::uint64_t next_ = 0;  // the producer's own: no consumer ever reads it
public:
  enum class Read { ok, nothing_new, overrun };

  explicit BroadcastRing(std::size_t capacity) : mask_(std::bit_ceil(capacity) - 1), slots_(new Slot[mask_ + 1]) {}

  void publish(const T& value)  // never waits, never fails
  {
    Slot& slot = slots_[next_ & mask_];
    slot.version.store(2 * next_ + 1, std::memory_order_relaxed);
    for (std::size_t i = 0; i < words; ++i) {
      std::uint64_t word;
      std::memcpy(&word, reinterpret_cast<const char*>(&value) + i * sizeof(word), sizeof(word));
      slot.value[i].store(word, std::memory_order_release);
    }
    slot.version.store(2 * next_ + 2, std::memory_order_release);
    ++next_;
  }

  // `cursor` is the consumer's own: the number of the message it wants next.
  Read read(std::uint64_t& cursor, T& value) const
  {
    const Slot& slot = slots_[cursor & mask_];
    const auto before = slot.version.load(std::memory_order_acquire);
    if (before < 2 * cursor + 2) return Read::nothing_new;
    T copy;
    for (std::size_t i = 0; i < words; ++i) {
      const std::uint64_t word = slot.value[i].load(std::memory_order_acquire);
      std::memcpy(reinterpret_cast<char*>(&copy) + i * sizeof(word), &word, sizeof(word));
    }
    if (slot.version.load(std::memory_order_relaxed) != 2 * cursor + 2) return Read::overrun;  // lapped
    value = copy;
    ++cursor;
    return Read::ok;
  }
};
