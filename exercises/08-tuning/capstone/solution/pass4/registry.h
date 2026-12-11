#pragma once

#include "record.h"
#include <map>
#include <string>

// The sensors the service knows, with their site and calibration.
class DeviceRegistry {
public:
  DeviceRegistry();
  const DeviceInfo& lookup(std::string_view device, Metric metric) const;

private:
  std::map<std::string, DeviceInfo> devices_;
};
