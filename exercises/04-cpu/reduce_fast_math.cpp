// Compiled with -O3 -fassociative-math -fno-signed-zeros -fno-trapping-math (see CMakeLists.txt).
#include "reduce.h"

double sum_reordered(std::span<const double> samples)
{
  double sum = 0.0;
  for (const double s : samples) sum += s;
  return sum;
}
