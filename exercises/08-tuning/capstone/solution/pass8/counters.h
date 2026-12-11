#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>

inline constexpr std::size_t cache_line_size = 64;

// What the service reports about itself. Written by the processing thread, read by the publisher.
struct Counters {
  std::mutex mutex;
  std::uint64_t records = 0;         // guarded by mutex
  std::uint64_t above_nominal = 0;   // guarded by mutex

  // Written by the publisher all the time: on a cache line of its own.
  alignas(cache_line_size) std::atomic<std::uint64_t> publisher_polls = 0;
};
