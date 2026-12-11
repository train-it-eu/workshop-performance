#include "telemetry.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace {

double percentile(const std::vector<double>& sorted, double p)
{
  const double position = p * static_cast<double>(sorted.size() - 1);
  const auto lower = static_cast<std::size_t>(std::floor(position));
  const auto upper = static_cast<std::size_t>(std::ceil(position));
  return std::lerp(sorted[lower], sorted[upper], position - static_cast<double>(lower));
}

channel_report analyze_channel(std::uint32_t channel, std::vector<double> values)
{
  const auto count = static_cast<double>(values.size());
  const double mean = std::reduce(values.begin(), values.end()) / count;
  const double variance =
    std::transform_reduce(values.begin(), values.end(), 0.0, std::plus{},
                          [=](double v) { return std::pow(v - mean, 2); }) / count;
  std::ranges::sort(values);
  return {.channel = channel,
          .samples = values.size(),
          .mean = mean,
          .std_dev = std::sqrt(variance),
          .median = percentile(values, 0.5),
          .p99 = percentile(values, 0.99)};
}

}  // namespace

std::vector<channel_report> analyze(const std::vector<record>& records)
{
  std::map<std::uint32_t, std::vector<double>> by_channel;
  for (const record& r : records) by_channel[r.channel].push_back(r.value);

  std::vector<channel_report> reports;
  for (auto& [channel, values] : by_channel) reports.push_back(analyze_channel(channel, std::move(values)));
  return reports;
}
