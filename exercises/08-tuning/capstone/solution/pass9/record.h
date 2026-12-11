#pragma once

#include <cstdint>
#include <string>
#include <string_view>

enum class Metric : std::uint8_t { temperature, pressure, humidity, vibration };
inline constexpr std::size_t metric_count = 4;

// One measurement, as it arrives from a sensor. The name points into the text of the batch.
struct Record {
  std::string_view device;
  Metric metric{};
  double value = 0.0;
  std::int64_t timestamp = 0;
};

// What the service knows about a sensor.
struct DeviceInfo {
  std::string site;
  double gain = 1.0;      // calibration: value * gain + offset
  double offset = 0.0;
  double nominal = 0.0;   // the value the sensor is expected to report
};
