#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// One line of a telemetry log: "<message id>;<channel>;<timestamp in ms>;<value>"
struct record {
  std::uint64_t message_id;
  std::uint32_t channel;
  std::uint64_t timestamp_ms;
  double value;
};

struct channel_report {
  std::uint32_t channel;
  std::size_t samples;
  double mean;
  double std_dev;
  double median;
  double p99;
};

// generate.cpp: stands in for reading the log file
[[nodiscard]] std::vector<std::string> generate_log(std::size_t lines);

// parse.cpp
[[nodiscard]] std::vector<record> parse(const std::vector<std::string>& lines);

// filter.cpp: a gateway may deliver the same message more than once
[[nodiscard]] std::vector<record> remove_duplicates(const std::vector<record>& records);

// statistics.cpp
[[nodiscard]] std::vector<channel_report> analyze(const std::vector<record>& records);

// report.cpp
[[nodiscard]] std::string format(const std::vector<channel_report>& reports);
