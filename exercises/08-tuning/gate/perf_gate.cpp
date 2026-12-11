// Exercise: A gate that fails only on a real regression
//
// CI runs this program on every change. It compares the candidate with the baseline and
// its exit code decides whether the change may be merged. Today it blocks one change
// in three, including the ones that changed nothing, so the team has stopped reading it.
//
// Make it a gate the team can trust: it passes `refactored` and fails `regressed`, every
// time, also when the machine is busy. `time_once()` and the three functions stay as they are.
//
//   perf_gate refactored|regressed

#include "gain.h"
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <print>
#include <string_view>
#include <vector>

namespace {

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

}  // namespace

int main(int argc, char* argv[])
{
  const std::string_view candidate = argc > 1 ? argv[1] : "refactored";

  const double before = time_once(baseline);
  const double after = candidate == "regressed" ? time_once(regressed) : time_once(refactored);

  std::println("baseline {:.1f} ns, {} {:.1f} ns", before, candidate, after);
  if (after > before) {
    std::println("FAILED: {} is slower than the baseline", candidate);
    return EXIT_FAILURE;
  }
  std::println("PASSED");
}
