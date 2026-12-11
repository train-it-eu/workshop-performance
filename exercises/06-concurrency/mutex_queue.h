// The queue everybody writes first: a std::deque behind a mutex.
#pragma once

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>

template<typename T>
class MutexQueue {
  std::mutex mutex_;
  std::condition_variable not_empty_;
  std::deque<T> items_;
  std::size_t capacity_;
public:
  explicit MutexQueue(std::size_t capacity) : capacity_(capacity) {}

  bool try_push(const T& value)
  {
    {
      const std::lock_guard lock(mutex_);
      if (items_.size() == capacity_) return false;
      items_.push_back(value);
    }
    not_empty_.notify_one();
    return true;
  }

  bool try_pop(T& value)
  {
    const std::lock_guard lock(mutex_);
    if (items_.empty()) return false;
    value = items_.front();
    items_.pop_front();
    return true;
  }

  // Sleeps until there is something to take.
  void pop(T& value)
  {
    std::unique_lock lock(mutex_);
    not_empty_.wait(lock, [&] { return !items_.empty(); });
    value = items_.front();
    items_.pop_front();
  }
};
