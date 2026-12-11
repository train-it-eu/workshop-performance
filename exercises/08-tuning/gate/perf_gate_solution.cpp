// Exercise: A gate that fails only on a real regression
// Solution
//
//   - both versions are measured many times, alternating, so a slow moment of the machine
//     hits both of them
//   - the medians are compared: noise only adds time, and one slow repetition must not decide
//   - the gate fails above a threshold that is larger than the spread of the measurement
//
//   perf_gate_solution refactored|regressed

#include "gain.h"
#include <cmath>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <print>
#include <string_view>
#include <vector>

namespace {

constexpr int repetitions = 31;
constexpr double threshold = 0.05;   // fail when the candidate is more than 5% slower

std::vector<float> make_buffer()
{
  std::vector<float> buffer(4096);
  for (std::size_t i = 0; i < buffer.size(); ++i) buffer[i] = std::sin(0.01f * static_cast<float>(i));
  return buffer;
}

// One measurement: nanoseconds per call, averaged over a short burst of calls.
using GainFunction = void (*)(std::span<float>, float);

// The three versions as the rest of the program sees them: functions in another module.
[[gnu::noinline]] void baseline(std::span<float> s, float gain) { apply_gain_baseline(s, gain); }
[[gnu::noinline]] void refactored(std::span<float> s, float gain) { apply_gain_refactored(s, gain); }
[[gnu::noinline]] void regressed(std::span<float> s, float gain) { apply_gain_regressed(s, gain); }

double time_once(GainFunction apply_gain)
{
  constexpr int calls = 2'000;
  auto buffer = make_buffer();
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < calls; ++i) {
    apply_gain(buffer, 1.5f);   // the samples saturate at once: the same work in every call
    // The compiler must assume that somebody reads the buffer.
    asm volatile("" : : "r"(buffer.data()) : "memory");
  }
  const std::chrono::duration<double, std::nano> elapsed = std::chrono::steady_clock::now() - start;
  return elapsed.count() / calls;
}

double median(std::vector<double> values)
{
  const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
  std::ranges::nth_element(values, middle);
  return *middle;
}

int gate(std::string_view name, GainFunction candidate)
{
  std::vector<double> before;
  std::vector<double> after;
  for (int i = 0; i < repetitions; ++i) {
    before.push_back(time_once(baseline));
    after.push_back(time_once(candidate));
  }
  const double change = median(after) / median(before) - 1.0;

  std::println("baseline {:.1f} ns, {} {:.1f} ns, {:+.1f}%", median(before), name, median(after),
               change * 100.0);
  if (change > threshold) {
    std::println("FAILED: {} is more than {:.0f}% slower than the baseline", name, threshold * 100.0);
    return EXIT_FAILURE;
  }
  std::println("PASSED");
  return EXIT_SUCCESS;
}

}  // namespace

int main(int argc, char* argv[])
{
  const std::string_view candidate = argc > 1 ? argv[1] : "refactored";

  return gate(candidate, candidate == "regressed" ? regressed : refactored);
}
