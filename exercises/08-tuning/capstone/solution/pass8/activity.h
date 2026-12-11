#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

// How recently every sensor reported: a row of 64 time slots per sensor, one byte each.
// A record raises the level of its slot, and every batch lets all the levels fade a little.
class ActivityMap {
public:
  void touch(std::string_view device, std::int64_t timestamp);
  void fade();

  std::uint64_t total() const;

private:
  static constexpr std::size_t rows = 8192;
  static constexpr std::size_t slots = 64;

  std::vector<std::uint8_t> levels_ = std::vector<std::uint8_t>(rows * slots);
};
