#pragma once
#include <span>

// One loop, compiled twice: by the rules of IEEE 754, and with permission to reorder (reduce_fast_math.cpp).
double sum_strict(std::span<const double> samples);
double sum_reordered(std::span<const double> samples);
