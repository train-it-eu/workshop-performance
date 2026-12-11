#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

struct burst_report {
  std::size_t bursts = 0;   // how many times the signal rose above `high`
  std::int64_t energy = 0;  // the sum of the samples inside the bursts
  std::int32_t peak = 0;    // the largest sample inside a burst
};

// Finds the bursts of a signal: a burst starts with a sample above `high`
// and lasts until a sample falls below `low`.
[[gnu::noinline]] inline burst_report find_bursts(std::span<const std::int32_t> samples, std::int32_t low,
                                                 std::int32_t high)
{
  burst_report report;
  bool inside = false;
  for (const std::int32_t sample : samples) {
    if (inside) {
      if (sample < low) {
        inside = false;
      } else {
        report.energy += sample;
        if (sample > report.peak) report.peak = sample;
      }
    } else if (sample > high) {
      inside = true;
      ++report.bursts;
      report.energy += sample;
    }
  }
  return report;
}

// A recording of `size` samples of noise, each between 0 and 999. The same seed gives the same recording.
inline std::vector<std::int32_t> record_noise(std::size_t size, unsigned seed = 2026)
{
  std::vector<std::int32_t> samples(size);
  std::mt19937 gen{seed};
  std::uniform_int_distribution<std::int32_t> level{0, 999};
  std::ranges::generate(samples, [&] { return level(gen); });
  return samples;
}
