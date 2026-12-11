#pragma once

#include <format>
#include <random>
#include <string>
#include <vector>

// The range in which a reading needs no attention.
struct limits {
  double low;
  double high;
};

// What the stations send: one reading per request, as text with three decimal places.
inline std::vector<std::string> generate_requests(std::size_t count)
{
  std::mt19937_64 gen{2026};
  std::normal_distribution<double> reading{20.0, 4.0};
  std::vector<std::string> requests;
  requests.reserve(count);
  while (requests.size() < count) requests.push_back(std::format("{:.3f}", std::clamp(reading(gen), 0.0, 99.0)));
  return requests;
}
