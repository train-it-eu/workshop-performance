#include "telemetry.h"
#include <charconv>
#include <stdexcept>

namespace {

template<typename T>
T next_field(std::string_view& line)
{
  const auto end = line.find(';');
  const std::string_view field = line.substr(0, end);
  line.remove_prefix(end == std::string_view::npos ? line.size() : end + 1);

  T value{};
  const auto [ptr, ec] = std::from_chars(field.data(), field.data() + field.size(), value);
  if (ec != std::errc{} || ptr != field.data() + field.size()) throw std::invalid_argument("malformed telemetry line");
  return value;
}

}  // namespace

std::vector<record> parse(const std::vector<std::string>& lines)
{
  std::vector<record> records;
  records.reserve(lines.size());
  for (std::string_view line : lines) {
    const auto message_id = next_field<std::uint64_t>(line);
    const auto channel = next_field<std::uint32_t>(line);
    const auto timestamp_ms = next_field<std::uint64_t>(line);
    const auto value = next_field<double>(line);
    records.push_back({message_id, channel, timestamp_ms, value});
  }
  return records;
}
