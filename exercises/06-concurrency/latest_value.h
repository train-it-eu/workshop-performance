// Sharing one value, larger than a register, with a thread that must never wait.
#pragma once

#include <atomic>
#include <memory>

#include <immintrin.h>

// The hot thread READS. It takes the value out of the slot while it uses it, so the writer
// knows when it may be replaced. Reader: two exchanges, never waits. Writer: allocates and spins.
template<typename T>
class ExchangedValue {
  std::atomic<T*> slot_;
  std::unique_ptr<T> owner_;  // touched by the writer only
public:
  explicit ExchangedValue(const T& value) : slot_(new T(value)), owner_(slot_.load()) {}

  template<typename Use>
  void read(Use use)  // one reader only
  {
    T* const current = slot_.exchange(nullptr, std::memory_order_acquire);
    use(*current);
    slot_.store(current, std::memory_order_release);
  }

  void write(const T& value)  // one writer only
  {
    auto fresh = std::make_unique<T>(value);
    for (T* expected = owner_.get();
         !slot_.compare_exchange_weak(expected, fresh.get(), std::memory_order_acq_rel);
         expected = owner_.get())
      _mm_pause();  // the reader is using the old value
    owner_ = std::move(fresh);  // nobody can see the old value any more: delete it
  }
};

// The hot thread WRITES, the other side wants only the latest value: two slots, and one atomic
// word that says which slot the writer uses, whether it is writing, and whether there is news.
// Writer: one locked instruction and a copy, never waits. Reader: spins while a write is in progress.
template<typename T>
class DoubleBuffer {
  static constexpr unsigned index = 1, busy = 2, fresh = 4;
  std::atomic<unsigned> state_ = 0;
  T slots_[2]{};
public:
  void write(const T& value)  // one writer only
  {
    const unsigned slot = state_.fetch_or(busy, std::memory_order_acquire) & index;
    slots_[slot] = value;
    state_.store(slot | fresh, std::memory_order_release);
  }

  bool read(T& value)  // one reader only; false: nothing new since the last read
  {
    unsigned state = state_.load(std::memory_order_relaxed);
    do {
      if (!(state & fresh)) return false;
      state &= ~busy;  // the swap may only happen between two writes
    } while (!state_.compare_exchange_weak(state, (state ^ index) & index, std::memory_order_acq_rel));
    value = slots_[state & index];  // the writer is in the other slot now
    return true;
  }
};
