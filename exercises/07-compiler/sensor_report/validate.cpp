#include "record.h"

bool is_valid(const record& r)
{
  if (r.channel >= channel_count()) return false;
  return r.value >= lowest_valid(r.what) && r.value <= highest_valid(r.what);
}
