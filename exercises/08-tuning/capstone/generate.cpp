#include "generate.h"
#include "record.h"
#include <array>
#include <format>
#include <iterator>
#include <string_view>

namespace {

constexpr std::array<std::string_view, metric_count> metric_names{"temperature", "pressure", "humidity",
                                                                   "vibration"};
constexpr std::size_t gateway_count = 16;
constexpr std::array<double, metric_count> metric_base{21.0, 1013.25, 45.0, 0.8};

}  // namespace

std::string device_name(std::size_t index)
{
  return std::format("gateway-{:02}/sensor-{:05}", index % gateway_count, index);
}

double nominal_value(std::size_t device, std::size_t metric)
{
  return metric_base[metric] * (1.0 + 0.0001 * static_cast<double>(device % 97));
}

std::string make_batch(std::mt19937_64& rng, std::size_t records)
{
  std::uniform_int_distribution<std::size_t> any_device(0, device_count - 1);
  std::uniform_int_distribution<std::size_t> any_metric(0, metric_count - 1);
  std::normal_distribution<double> noise(0.0, 0.02);

  std::string batch;
  batch.reserve(records * 48);
  std::int64_t timestamp = 1'765'238'400'000;
  for (std::size_t i = 0; i < records; ++i) {
    const auto device = any_device(rng);
    const auto metric = any_metric(rng);
    const double value = nominal_value(device, metric) * (1.0 + noise(rng));
    std::format_to(std::back_inserter(batch), "gateway-{:02}/sensor-{:05};{};{:.3f};{}\n",
                   device % gateway_count, device, metric_names[metric], value, timestamp += 3);
  }
  return batch;
}
