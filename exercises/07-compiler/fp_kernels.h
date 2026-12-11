#pragma once

#include <cstddef>

// The same source (fp_kernels.cpp) compiled twice, with different floating-point rules.
namespace strict {
float total(const float* samples, std::size_t count);
void magnitudes(float* out, const float* power, std::size_t count);
}  // namespace strict

namespace relaxed {
float total(const float* samples, std::size_t count);
void magnitudes(float* out, const float* power, std::size_t count);
}  // namespace relaxed
