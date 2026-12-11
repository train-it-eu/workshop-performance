// Compiled twice: as namespace strict with the default floating-point rules, and as
// namespace relaxed with the flags listed in CMakeLists.txt.

#include "fp_kernels.h"
#include <cmath>

namespace FP_VARIANT {

float total(const float* samples, std::size_t count)
{
  float sum = 0;
  for (std::size_t i = 0; i < count; ++i) sum += samples[i];
  return sum;
}

void magnitudes(float* __restrict__ out, const float* power, std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) out[i] = std::sqrt(power[i]);
}

}  // namespace FP_VARIANT
