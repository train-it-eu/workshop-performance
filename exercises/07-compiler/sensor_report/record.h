#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// One line of a sensor log: "<timestamp>,<kind><channel>,<value>", for example
// "1702030405,T12,2150". The kind is T(emperature), P(ressure), H(umidity) or E(rror).
enum class kind : std::uint8_t { temperature, pressure, humidity, error };

struct record {
  std::uint64_t timestamp;
  kind what;
  std::uint32_t channel;
  std::int32_t value;
};

struct channel_stats {
  std::uint64_t count = 0;
  std::int64_t sum = 0;
  std::int32_t min = INT32_MAX;
  std::int32_t max = INT32_MIN;
};

struct report {
  std::vector<channel_stats> channels;
  std::uint64_t rejected = 0;
  std::uint64_t errors = 0;
};

// text.cpp: the smallest building blocks
bool is_digit(char c);
bool skip(std::string_view& text, char expected);
bool read_number(std::string_view& text, std::uint64_t& out);

// parse.cpp
bool parse_line(std::string_view line, record& out);

// limits.cpp
std::int32_t lowest_valid(kind what);
std::int32_t highest_valid(kind what);
std::uint32_t channel_count();

// validate.cpp
bool is_valid(const record& r);

// stats.cpp
void accumulate(report& into, const record& r);
std::uint64_t fingerprint(const report& r);

// generate.cpp
std::vector<std::string> generate_log(std::size_t lines);
