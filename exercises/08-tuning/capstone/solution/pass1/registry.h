#pragma once

#include "record.h"
#include <map>
#include <string>

// The sensors the service knows, with their site and calibration.
class DeviceRegistry {
public:
  DeviceRegistry();
  DeviceInfo lookup(std::string device, Metric metric) const;

private:
  std::map<std::string, DeviceInfo> devices_;
};
