#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <numeric>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using latency = std::chrono::nanoseconds;

// The value below which the fraction `p` of the samples falls. `sorted` must be sorted.
inline latency percentile(const std::vector<latency>& sorted, double p)
{
  return sorted[static_cast<std::size_t>(p * static_cast<double>(sorted.size() - 1))];
}

// One line: how many samples, and what the distribution looks like in numbers.
inline void print_summary(std::FILE* out, std::string_view name, std::vector<latency> samples)
{
  if (samples.empty()) return;
  std::ranges::sort(samples);
  const latency mean = std::reduce(samples.begin(), samples.end()) / static_cast<long>(samples.size());
  std::println(out, "{:<14} {:>8} samples  min {:>7}  median {:>7}  mean {:>7}  p99 {:>7}  p99.9 {:>8}  max {:>10}", name,
               samples.size(), samples.front(), percentile(samples, 0.5), mean, percentile(samples, 0.99),
               percentile(samples, 0.999), samples.back());
}

inline void print_summary(std::string_view name, std::vector<latency> samples)
{
  print_summary(stdout, name, std::move(samples));
}

// A histogram drawn with text: one line per bucket of `width`, from 0 up to `limit`.
// The last line collects everything above the limit.
inline void print_histogram(std::string_view name, const std::vector<latency>& samples, latency width, latency limit)
{
  if (samples.empty()) return;
  std::vector<std::size_t> buckets(static_cast<std::size_t>(limit / width) + 1);
  for (const latency sample : samples) ++buckets[static_cast<std::size_t>(std::min(sample, limit) / width)];
  const std::size_t tallest = std::ranges::max(buckets);
  std::println("{}", name);
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    const bool last = i + 1 == buckets.size();
    std::println("{:>2}{:>6} {:>8} {}", last ? ">=" : "", static_cast<long>(i) * width, buckets[i],
                 std::string(buckets[i] * 60 / tallest, '#'));
  }
}
