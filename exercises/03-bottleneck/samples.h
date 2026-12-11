// Input data shared by the benchmarks of this chapter.
#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

// Sensor samples: uniformly distributed readings in [0, 1).
inline std::vector<double> make_samples(std::size_t count)
{
  std::vector<double> samples(count);
  std::mt19937_64 gen{42};
  std::uniform_real_distribution<double> reading{0.0, 1.0};
  for (double& s : samples) s = reading(gen);
  return samples;
}

// Raw 64-bit values, e.g. two fields of a telemetry frame.
inline std::vector<std::uint64_t> make_values(std::size_t count, std::uint64_t seed)
{
  std::vector<std::uint64_t> values(count);
  std::mt19937_64 gen{seed};
  for (auto& v : values) v = gen();
  return values;
}
