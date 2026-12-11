// Exercise: Where does the time go?
// Solution

#include "telemetry.h"
#include <unordered_set>

std::vector<record> remove_duplicates(const std::vector<record>& records)
{
  std::vector<record> unique;
  unique.reserve(records.size());
  std::unordered_set<std::uint64_t> seen;
  seen.reserve(records.size());
  for (const record& r : records)
    if (seen.insert(r.message_id).second) unique.push_back(r);
  return unique;
}
