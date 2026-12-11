#include "registry.h"
#include "generate.h"
#include <format>
#include <stdexcept>

DeviceRegistry::DeviceRegistry()
{
  devices_.reserve(device_count);
  infos_.reserve(device_count * metric_count);
  for (std::size_t device = 0; device < device_count; ++device) {
    devices_.emplace(device_name(device), static_cast<std::uint32_t>(device));
    for (std::size_t metric = 0; metric < metric_count; ++metric) {
      DeviceInfo info;
      info.site = std::format("plant-{:02}/hall-{}/line-{}", device % 12, device % 5, device % 7);
      info.gain = 1.0 + 0.001 * static_cast<double>(device % 9);
      info.offset = 0.01 * static_cast<double>(metric);
      info.nominal = nominal_value(device, metric) * info.gain + info.offset;
      infos_.push_back(std::move(info));
    }
  }
}

std::uint32_t DeviceRegistry::index_of(std::string_view device, Metric metric) const
{
  const auto it = devices_.find(device);
  if (it == devices_.end()) throw std::out_of_range("unknown device: " + std::string(device));
  return it->second * static_cast<std::uint32_t>(metric_count) + static_cast<std::uint32_t>(metric);
}
