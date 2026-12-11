#pragma once

#include <cstdint>

// The three nested periods of a time-triggered bus, in microseconds.
struct schedule {
  std::uint64_t hyperperiod;
  std::uint64_t cycle;
  std::uint64_t slot;
};

// Where inside its slot a timestamp falls.
inline std::uint64_t phase(std::uint64_t timestamp, const schedule& s)
{
  return timestamp % s.hyperperiod % s.cycle % s.slot;
}

// Stand-ins for the configuration file and the network: the compiler cannot see through them.
[[gnu::noinline]] inline schedule load_schedule() { return {.hyperperiod = 1'000'003, .cycle = 5'003, .slot = 251}; }
[[gnu::noinline]] inline std::uint64_t receive_timestamp() { return 1'765'000'000'123'456'789; }
