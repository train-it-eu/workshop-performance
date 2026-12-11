#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

// What the service reports about itself. Written by the processing thread, read by the publisher.
struct Counters {
  std::mutex mutex;
  std::uint64_t records = 0;         // guarded by mutex
  std::uint64_t above_nominal = 0;   // guarded by mutex
  std::atomic<std::uint64_t> publisher_polls = 0;
};
