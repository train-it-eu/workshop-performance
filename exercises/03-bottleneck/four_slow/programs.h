#pragma once

#include <cstdint>
#include <span>

// One reading delivered by a sensor gateway.
struct record {
  std::uint32_t id;
  std::uint16_t channel;  // 0..15
  std::uint16_t value;    // 0..999
};

// Each program processes all the records `passes` times and returns a result that depends on all of them.
std::uint64_t fingerprint(std::span<const record> records, int passes);
std::uint64_t alarms(std::span<const record> records, int passes);
std::uint64_t route(std::span<const record> records, int passes);
std::uint64_t journal(std::span<const record> records, int passes);
