// The same functions as a plain program, to count instructions instead of time:
//
//   valgrind --tool=callgrind --callgrind-out-file=/dev/null ./gain_instructions regressed
//
// The number after "Collected" is the same in every run, on any machine with this binary.
//
//   gain_instructions baseline|refactored|regressed

#include "gain.h"
#include <cmath>
#include <print>
#include <string_view>
#include <vector>

int main(int argc, char* argv[])
{
  const std::string_view version = argc > 1 ? argv[1] : "baseline";
  std::vector<float> buffer(4096);
  for (std::size_t i = 0; i < buffer.size(); ++i) buffer[i] = std::sin(0.01f * static_cast<float>(i));

  for (int call = 0; call < 1000; ++call) {
    if (version == "refactored")
      apply_gain_refactored(buffer, 1.5f);
    else if (version == "regressed")
      apply_gain_regressed(buffer, 1.5f);
    else
      apply_gain_baseline(buffer, 1.5f);
    asm volatile("" : : "r"(buffer.data()) : "memory");
  }
  std::println("{}: {}", version, buffer[100]);
}
