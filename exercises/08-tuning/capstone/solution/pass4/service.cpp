#include "service.h"
#include "parse.h"

void Service::process(std::string_view batch)
{
  parse_batch(batch, records_);
  for (const auto& record : records_) {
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
