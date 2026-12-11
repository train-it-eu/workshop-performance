#include "activity.h"
#include <functional>
#include <numeric>

void ActivityMap::touch(std::string_view device, std::int64_t timestamp)
{
  const std::size_t row = std::hash<std::string_view>{}(device) % rows;
  std::uint8_t& level = levels_[row * slots + static_cast<std::size_t>(timestamp) % slots];
  if (level < 240) level += 16;
}

void ActivityMap::fade()
{
  for (std::size_t i = 0; i < levels_.size(); ++i) levels_[i] -= levels_[i] >> 2;
}

std::uint64_t ActivityMap::total() const
{
  return std::accumulate(levels_.begin(), levels_.end(), std::uint64_t{0});
}
