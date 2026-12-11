#include "telemetry.h"
#include <format>

std::string format(const std::vector<channel_report>& reports)
{
  std::string out = "channel  samples     mean  std dev   median      p99\n";
  for (const channel_report& r : reports)
    out += std::format("{:>7} {:>8} {:>8.3f} {:>8.3f} {:>8.3f} {:>8.3f}\n", r.channel, r.samples, r.mean, r.std_dev,
                       r.median, r.p99);
  return out;
}
