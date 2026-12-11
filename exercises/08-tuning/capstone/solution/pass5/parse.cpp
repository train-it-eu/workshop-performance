#include "parse.h"
#include <array>
#include <charconv>
#include <stdexcept>

namespace {

const std::array<std::string, metric_count> metric_names{"temperature", "pressure", "humidity", "vibration"};

// Removes the text up to the separator from the front of `text` and returns it.
std::string_view take(std::string_view& text, char separator)
{
  const auto end = text.find(separator);
  if (end == std::string_view::npos) throw std::invalid_argument("malformed record");
  const std::string_view field = text.substr(0, end);
  text.remove_prefix(end + 1);
  return field;
}

template<typename T>
T to_number(std::string_view text)
{
  T value{};
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size())
    throw std::invalid_argument("malformed number: " + std::string(text));
  return value;
}

}  // namespace

Metric to_metric(std::string_view name)
{
  for (std::size_t i = 0; i < metric_count; ++i)
    if (metric_names[i] == name) return static_cast<Metric>(i);
  throw std::invalid_argument("unknown metric: " + std::string(name));
}

const std::string& to_string(Metric metric)
{
  return metric_names[static_cast<std::size_t>(metric)];
}

void parse_batch(std::string_view batch, std::vector<Record>& records)
{
  records.clear();
  while (!batch.empty()) {
    Record record;
    record.device = take(batch, ';');
    record.metric = to_metric(take(batch, ';'));
    record.value = to_number<double>(take(batch, ';'));
    record.timestamp = to_number<std::int64_t>(take(batch, '\n'));
    records.push_back(record);
  }
}
