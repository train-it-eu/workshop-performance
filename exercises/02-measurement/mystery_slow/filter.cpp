#include "telemetry.h"
#include <algorithm>

namespace {

bool already_seen(const std::vector<std::uint64_t>& seen, std::uint64_t message_id)
{
  return std::ranges::find(seen, message_id) != seen.end();
}

}  // namespace

std::vector<record> remove_duplicates(const std::vector<record>& records)
{
  std::vector<record> unique;
  std::vector<std::uint64_t> seen;
  for (const record& r : records) {
    if (already_seen(seen, r.message_id)) continue;
    seen.push_back(r.message_id);
    unique.push_back(r);
  }
  return unique;
}
