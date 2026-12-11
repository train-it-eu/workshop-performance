#include "activity.h"
#include <functional>
#include <numeric>
#include <span>

void ActivityMap::touch(std::string_view device, std::int64_t timestamp)
{
  const std::size_t row = std::hash<std::string_view>{}(device) % rows;
  std::uint8_t& level = levels_[row * slots + static_cast<std::size_t>(timestamp) % slots];
  if (level < 240) level += 16;
}

void ActivityMap::fade()
{
  // A store through a byte may change anything, levels_ itself included: with the member in
  // the loop the compiler reloads its pointer for every byte and cannot vectorize. A local view
  // of the data cannot be changed by those stores.
  const std::span<std::uint8_t> levels{levels_};
  for (std::uint8_t& level : levels) level -= level >> 2;
}

std::uint64_t ActivityMap::total() const
{
  return std::accumulate(levels_.begin(), levels_.end(), std::uint64_t{0});
}
