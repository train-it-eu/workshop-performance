// Three spinlocks, from the one everybody writes first to the one worth using.
#pragma once

#include <atomic>
#include <thread>

#include <immintrin.h>

// Every attempt is a locked exchange: a write, whether or not the lock is free.
class SpinlockNaive {
  std::atomic<bool> locked_ = false;
public:
  void lock()
  {
    while (locked_.exchange(true, std::memory_order_acquire)) {}
  }
  void unlock() { locked_.store(false, std::memory_order_release); }
};

// Test and test-and-set: wait by reading, and tell the CPU it is a spin loop.
class SpinlockPause {
  std::atomic<bool> locked_ = false;
public:
  bool try_lock()
  {
    return !locked_.load(std::memory_order_relaxed) && !locked_.exchange(true, std::memory_order_acquire);
  }
  void lock()
  {
    while (!try_lock()) _mm_pause();
  }
  void unlock() { locked_.store(false, std::memory_order_release); }
};

// Exponential backoff, then give the core to somebody who can use it.
class SpinlockBackoff {
  std::atomic<bool> locked_ = false;
public:
  bool try_lock()
  {
    return !locked_.load(std::memory_order_relaxed) && !locked_.exchange(true, std::memory_order_acquire);
  }
  void lock()
  {
    for (int spins = 1; !try_lock();) {
      if (spins <= 64) {
        for (int i = 0; i < spins; ++i) _mm_pause();
        spins *= 2;
      }
      else
        std::this_thread::yield();
    }
  }
  void unlock() { locked_.store(false, std::memory_order_release); }
};
