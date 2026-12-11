#pragma once

#include <algorithm>
#include <span>

// Three versions of the same function: scale an audio buffer and keep every sample in [-1, 1].

// What is in production today.
inline void apply_gain_baseline(std::span<float> samples, float gain)
{
  for (float& sample : samples) sample = std::clamp(sample * gain, -1.0f, 1.0f);
}

// A refactoring: the same work, with the arithmetic of one sample in a function of its own.
inline float amplified(float sample, float gain)
{
  return std::clamp(sample * gain, -1.0f, 1.0f);
}

inline void apply_gain_refactored(std::span<float> samples, float gain)
{
  for (float& sample : samples) sample = amplified(sample, gain);
}

// A change that kept the result and added work: the first block is clamped a second time.
inline void apply_gain_regressed(std::span<float> samples, float gain)
{
  apply_gain_baseline(samples, gain);
  for (float& sample : samples.first(samples.size() / 8)) sample = std::clamp(sample, -1.0f, 1.0f);
}
