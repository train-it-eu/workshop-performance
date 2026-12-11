#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

struct reading {
  std::uint32_t sensor_id;
  std::int32_t raw;

  double celsius() const { return raw * 0.0625; }
};

// The same source (flag_kernels.cpp) compiled once per set of flags; see CMakeLists.txt.
#define DECLARE_KERNELS(variant)                                                           \
  namespace variant {                                                                      \
  std::size_t count_in_range(const std::vector<reading>& readings, double low, double high); \
  void apply_gain(std::span<float> samples, float gain);                                   \
  std::uint64_t sum_fields(std::string_view line);                                         \
  std::int64_t sum_window(std::span<const std::int32_t> window);                           \
  }

DECLARE_KERNELS(O0)
DECLARE_KERNELS(Og)
DECLARE_KERNELS(O1)
DECLARE_KERNELS(O2)
DECLARE_KERNELS(O3)
DECLARE_KERNELS(Os)
DECLARE_KERNELS(O2_avx2)
DECLARE_KERNELS(O3_avx2)
DECLARE_KERNELS(O3_native)
