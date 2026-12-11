#pragma once

#include <cstddef>
#include <random>
#include <string>

inline constexpr std::size_t device_count = 2'000;

// The name of the sensor with the given index: "gateway-10/sensor-00042"
std::string device_name(std::size_t index);

// The value a sensor is expected to report for a metric.
double nominal_value(std::size_t device, std::size_t metric);

// One batch as it arrives from a gateway: a line of text per record
//   gateway-10/sensor-00042;pressure;1013.250;1765238400123
std::string make_batch(std::mt19937_64& rng, std::size_t records);
