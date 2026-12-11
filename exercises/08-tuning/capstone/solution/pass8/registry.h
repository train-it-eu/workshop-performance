#pragma once

#include "record.h"
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Hashes a name without making a std::string of it first.
struct NameHash {
  using is_transparent = void;
  std::size_t operator()(std::string_view name) const { return std::hash<std::string_view>{}(name); }
};

// The sensors the service knows, with their site and calibration.
class DeviceRegistry {
public:
  DeviceRegistry();

  // The dense index of one metric of one sensor: the key of everything kept per metric.
  std::uint32_t index_of(std::string_view device, Metric metric) const;
  const DeviceInfo& info(std::uint32_t index) const { return infos_[index]; }
  std::size_t size() const { return infos_.size(); }

private:
  std::unordered_map<std::string, std::uint32_t, NameHash, std::equal_to<>> devices_;
  std::vector<DeviceInfo> infos_;   // metric_count entries per sensor
};
