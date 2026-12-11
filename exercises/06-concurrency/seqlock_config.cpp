// Exercise: A configuration read by a hot thread
//
// The hot thread reads the current configuration on every iteration; an updater replaces it
// now and then. A mutex was too slow, so somebody wrote this sequence lock. It is fast, the
// consistency check in the test has never failed, and it has been in production for a year.
//
// Decide whether it is correct. `seqlock_config_tsan` is the same program built with
// -fsanitize=thread: make it run clean, and keep the hot thread as fast as it is now.
//
//   taskset -c 6-7 ./seqlock_config
//   taskset -c 6-7 ./seqlock_config_tsan
#include "seqlock_config_measure.h"

class LatestConfig {
  std::atomic<std::uint32_t> sequence_ = 0;  // odd while the updater is writing
  Config config_{};
public:
  void store(const Config& config)  // the updater only
  {
    const auto sequence = sequence_.load(std::memory_order_relaxed);
    sequence_.store(sequence + 1, std::memory_order_relaxed);
    config_ = config;
    sequence_.store(sequence + 2, std::memory_order_release);
  }

  Config load() const
  {
    Config copy;
    std::uint32_t before, after;
    do {
      before = sequence_.load(std::memory_order_acquire);
      copy = config_;
      after = sequence_.load(std::memory_order_relaxed);
    } while (before != after || (before & 1));
    return copy;
  }
};

int main() { return measure_config<LatestConfig>(); }
