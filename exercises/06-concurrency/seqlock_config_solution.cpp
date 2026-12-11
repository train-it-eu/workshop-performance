// Exercise: A configuration read by a hot thread
// Solution
//
// The algorithm was right; the plain `copy = config_` was not. The reader copies the
// configuration while the updater may be writing it, and throws a torn copy away afterwards.
// The language does not care that it is thrown away: an unsynchronised read of something
// another thread writes is a data race, and the optimizer may assume it never happens.
//
// The fix keeps the algorithm and makes every access to the payload an atomic one: loads and
// stores of 64-bit words, which are plain `mov` instructions on x86. They are acquire and release
// so that a reader that saw a word of a new configuration also sees the odd sequence number.
//
//   taskset -c 6-7 ./seqlock_config_solution
//   taskset -c 6-7 ./seqlock_config_solution_tsan
#include "seqlock_config_measure.h"

#include <array>
#include <cstring>

class LatestConfig {
  static constexpr std::size_t words = sizeof(Config) / sizeof(std::uint64_t);
  std::atomic<std::uint32_t> sequence_ = 0;  // odd while the updater is writing
  std::array<std::atomic<std::uint64_t>, words> config_{};
public:
  void store(const Config& config)  // the updater only
  {
    const auto sequence = sequence_.load(std::memory_order_relaxed);
    sequence_.store(sequence + 1, std::memory_order_relaxed);
    for (std::size_t i = 0; i < words; ++i) {
      std::uint64_t word;
      std::memcpy(&word, reinterpret_cast<const char*>(&config) + i * sizeof(word), sizeof(word));
      config_[i].store(word, std::memory_order_release);
    }
    sequence_.store(sequence + 2, std::memory_order_release);
  }

  Config load() const
  {
    Config copy;
    std::uint32_t before, after;
    do {
      before = sequence_.load(std::memory_order_acquire);
      for (std::size_t i = 0; i < words; ++i) {
        const std::uint64_t word = config_[i].load(std::memory_order_acquire);
        std::memcpy(reinterpret_cast<char*>(&copy) + i * sizeof(word), &word, sizeof(word));
      }
      after = sequence_.load(std::memory_order_relaxed);
    } while (before != after || (before & 1));
    return copy;
  }
};

int main() { return measure_config<LatestConfig>(); }
