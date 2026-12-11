#include "service.h"
#include "parse.h"

void Service::process(std::string_view batch)
{
  parse_batch(batch, records_);
  std::uint64_t above_nominal = 0;
  for (const auto& record : records_) {
    const std::uint32_t index = registry_.index_of(record.device, record.metric);
    const DeviceInfo& info = registry_.info(index);
    const double value = record.value * info.gain + info.offset;
    aggregator_.add(index, info.nominal, value);
    activity_.touch(record.device, record.timestamp);
    if (value > info.nominal) ++above_nominal;
  }
  activity_.fade();

  std::lock_guard lock(counters_.mutex);
  counters_.records += records_.size();
  counters_.above_nominal += above_nominal;
}
