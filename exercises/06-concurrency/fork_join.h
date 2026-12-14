// Two ways to run a loop on several threads: start them for every call, or keep them waiting.
#pragma once

#include "harness.h"

#include <condition_variable>
#include <functional>
#include <mutex>

// Starts `threads - 1` threads for this one call; the caller runs the first chunk itself.
template<typename Body>
void parallel_for_spawn(std::size_t size, int threads, Body body)
{
  const auto chunk = size / static_cast<std::size_t>(threads);
  std::vector<std::jthread> workers;
  for (int t = 1; t < threads; ++t)
    workers.emplace_back([=] {
      bench::pin_to(t);   // as the pool's threads do: a new thread inherits its creator's one-core mask
      const auto first = chunk * static_cast<std::size_t>(t);
      body(first, t == threads - 1 ? size : first + chunk);
    });
  body(0, threads == 1 ? size : chunk);
}

// Workers that are started once and sleep between two loops.
class ForkJoinPool {
  std::mutex mutex_;
  std::condition_variable wake_;
  std::function<void(int)> task_;
  std::uint64_t generation_ = 0;
  bool stop_ = false;
  std::atomic<int> pending_ = 0;
  std::vector<std::jthread> workers_;
public:
  explicit ForkJoinPool(int threads)
  {
    for (int t = 1; t < threads; ++t)
      workers_.emplace_back([this, t] {
        bench::pin_to(t);
        for (std::uint64_t seen = 0;;) {
          std::function<void(int)> task;
          {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [&] { return stop_ || generation_ != seen; });
            if (stop_) return;
            seen = generation_;
            task = task_;
          }
          task(t);
          pending_.fetch_sub(1, std::memory_order_release);
        }
      });
  }

  ~ForkJoinPool()
  {
    {
      const std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_all();
  }

  int threads() const { return static_cast<int>(workers_.size()) + 1; }

  template<typename Body>
  void parallel_for(std::size_t size, Body body)
  {
    const int count = threads();
    const auto chunk = size / static_cast<std::size_t>(count);
    const auto run = [&](int t) {
      const auto first = chunk * static_cast<std::size_t>(t);
      body(first, t == count - 1 ? size : first + chunk);
    };
    {
      const std::lock_guard lock(mutex_);
      task_ = run;
      pending_.store(count - 1, std::memory_order_relaxed);
      ++generation_;
    }
    wake_.notify_all();
    run(0);
    while (pending_.load(std::memory_order_acquire) != 0) _mm_pause();
  }
};
