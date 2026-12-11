// The same function, on the same data, called eight times in a row and timed each time.
// Then two "competitors" are compared one after the other: both are the same function.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <print>
#include <random>
#include <vector>

std::vector<std::int16_t> record(std::size_t size)
{
  std::vector<std::int16_t> samples(size);
  std::mt19937 gen{42};
  std::ranges::generate(samples, [&] { return static_cast<std::int16_t>(gen()); });
  return samples;
}

// Raw 16-bit audio samples to floating point between -1 and 1.
[[gnu::noinline]] std::vector<float> to_float(const std::vector<std::int16_t>& samples)
{
  std::vector<float> result(samples.size());
  std::ranges::transform(samples, result.begin(), [](std::int16_t s) { return static_cast<float>(s) / 32768.0f; });
  return result;
}

volatile float sink;

std::chrono::nanoseconds time_one_call(const std::vector<std::int16_t>& samples)
{
  const auto start = std::chrono::steady_clock::now();
  sink = to_float(samples).back();
  return std::chrono::steady_clock::now() - start;
}

std::chrono::nanoseconds scenario(const std::vector<std::int16_t>& samples, int calls)
{
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < calls; ++i) sink = to_float(samples).back();
  return (std::chrono::steady_clock::now() - start) / calls;
}

int main(int argc, char*[])
{
  const auto samples = record(48'000);  // one second of audio

  if (argc == 1) {
    for (int call = 1; call <= 8; ++call) std::println("call {}: {:>8}", call, time_one_call(samples));
  } else {
    std::println("scenario A: {:>8} per call", scenario(samples, 10));
    std::println("scenario B: {:>8} per call", scenario(samples, 10));
  }
}
