// Exercise: How quiet is this core?
//
// The program reads the clock in a tight loop and records the time between two consecutive
// reads. Nothing in the loop can take longer than a few nanoseconds, so every longer gap is
// time the machine took away from the program.
//
// Turn the raw gaps into numbers that can be compared between two runs. Then compare:
// a pinned run with one the scheduler is free to move, and a quiet machine with a busy one.
//
//   jitter [samples]              e.g.  taskset -c 3 ./jitter

#include "tsc_clock.h"
#include <cstdlib>
#include <print>
#include <vector>

int main(int argc, char* argv[])
{
  const std::size_t samples = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 20'000'000;
  const double ns_per_tick = nanoseconds_per_tick();

  std::vector<std::uint32_t> gaps(samples);   // zero-filled: every page is touched before the loop
  std::uint64_t previous = ticks();
  for (auto& gap : gaps) {
    const std::uint64_t now = ticks();
    gap = static_cast<std::uint32_t>(now - previous);
    previous = now;
  }

  std::println("{} samples, one tick is {:.4f} ns", samples, ns_per_tick);
  for (std::size_t i = 0; i < 32 && i < samples; ++i)
    std::println("{:8.1f} ns", static_cast<double>(gaps[i]) * ns_per_tick);
}
