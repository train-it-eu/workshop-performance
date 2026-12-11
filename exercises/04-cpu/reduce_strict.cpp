#include "reduce.h"

double sum_strict(std::span<const double> samples)
{
  double sum = 0.0;
  for (const double s : samples) sum += s;
  return sum;
}
