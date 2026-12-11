#include "record.h"

std::int32_t lowest_valid(kind what)
{
  switch (what) {
    case kind::error: return 0;
    case kind::humidity: return 0;
    case kind::pressure: return 80000;
    case kind::temperature: return -4000;
  }
  return 0;
}

std::int32_t highest_valid(kind what)
{
  switch (what) {
    case kind::error: return 255;
    case kind::humidity: return 10000;
    case kind::pressure: return 120000;
    case kind::temperature: return 12500;
  }
  return 0;
}

std::uint32_t channel_count() { return 64; }
