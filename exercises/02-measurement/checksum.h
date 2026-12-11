#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

// The checksum closing every telemetry frame: the sum of its bytes.
inline std::uint32_t checksum(std::span<const std::uint8_t> frame)
{
  std::uint32_t sum = 0;
  for (const std::uint8_t byte : frame) sum += byte;
  return sum;
}

// The same checksum "optimized by hand": four bytes per iteration, four running sums.
inline std::uint32_t checksum_unrolled(std::span<const std::uint8_t> frame)
{
  std::uint32_t sum0 = 0, sum1 = 0, sum2 = 0, sum3 = 0;
  std::size_t i = 0;
  for (; i + 4 <= frame.size(); i += 4) {
    sum0 += frame[i];
    sum1 += frame[i + 1];
    sum2 += frame[i + 2];
    sum3 += frame[i + 3];
  }
  for (; i < frame.size(); ++i) sum0 += frame[i];
  return sum0 + sum1 + sum2 + sum3;
}
