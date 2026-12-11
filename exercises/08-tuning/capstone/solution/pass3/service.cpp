#include "service.h"
#include "parse.h"

void Service::process(const std::string& batch)
{
  const std::vector<Record> records = parse_batch(batch);
  for (const auto& record : records) {
    const DeviceInfo& info = registry_.lookup(record.device, record.metric);
    const double value = record.value * info.gain + info.offset;
    aggregator_.add(record, info, value);
    activity_.touch(record.device, record.timestamp);

    std::lock_guard lock(counters_.mutex);
    ++counters_.records;
    if (value > info.nominal) ++counters_.above_nominal;
  }
  activity_.fade();
}
