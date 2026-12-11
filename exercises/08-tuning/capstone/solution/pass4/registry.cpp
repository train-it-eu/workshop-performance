#include "registry.h"
#include "generate.h"
#include "parse.h"
#include <format>
#include <stdexcept>

DeviceRegistry::DeviceRegistry()
{
  for (std::size_t device = 0; device < device_count; ++device)
    for (std::size_t metric = 0; metric < metric_count; ++metric) {
      DeviceInfo info;
      info.site = std::format("plant-{:02}/hall-{}/line-{}", device % 12, device % 5, device % 7);
      info.gain = 1.0 + 0.001 * static_cast<double>(device % 9);
      info.offset = 0.01 * static_cast<double>(metric);
      info.nominal = nominal_value(device, metric) * info.gain + info.offset;
      devices_[device_name(device) + ":" + to_string(static_cast<Metric>(metric))] = info;
    }
}

const DeviceInfo& DeviceRegistry::lookup(std::string_view device, Metric metric) const
{
  const auto it = devices_.find(std::string(device) + ":" + to_string(metric));
  if (it == devices_.end()) throw std::out_of_range("unknown device: " + std::string(device));
  return it->second;
}
