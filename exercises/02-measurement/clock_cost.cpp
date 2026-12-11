// Exercise: What does the clock cost?
//
// Every timer in the code reads a clock twice. Before a timer goes around a function that
// takes 50 ns, we want to know what reading the clock costs.
//
// This program reads a clock in a tight loop and reports the smallest difference between
// two consecutive readings: the fastest the clock can be read twice in a row.
//
// Run it and decide whether you believe the answer. Make the program report what reading
// std::chrono::steady_clock really costs on this machine, and compare it with the other
// clocks of the standard library.

#include <algorithm>
#include <chrono>
#include <limits>
#include <print>

template<typename Clock>
typename Clock::duration smallest_gap(int readings = 1'000'000)
{
  auto smallest = std::numeric_limits<typename Clock::duration>::max();
  auto previous = Clock::now();
  for (int i = 0; i < readings; ++i) {
    const auto now = Clock::now();
    smallest = std::min(smallest, now - previous);
    previous = now;
  }
  return smallest;
}

int main()
{
  std::println("steady_clock: {}", std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     smallest_gap<std::chrono::steady_clock>()));
}
