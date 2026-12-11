#include "parse.h"
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

const std::vector<std::pair<std::string, Metric>> metric_names{{"temperature", Metric::temperature},
                                                               {"pressure", Metric::pressure},
                                                               {"humidity", Metric::humidity},
                                                               {"vibration", Metric::vibration}};

std::vector<std::string> split(std::string text, char separator)
{
  std::vector<std::string> parts;
  std::istringstream stream(text);
  std::string part;
  while (std::getline(stream, part, separator)) parts.push_back(part);
  return parts;
}

}  // namespace

Metric to_metric(std::string name)
{
  for (auto entry : metric_names)
    if (entry.first == name) return entry.second;
  throw std::invalid_argument("unknown metric: " + name);
}

std::string to_string(Metric metric)
{
  for (auto entry : metric_names)
    if (entry.second == metric) return entry.first;
  throw std::invalid_argument("unknown metric");
}

std::vector<Record> parse_batch(std::string batch)
{
  std::vector<Record> records;
  for (auto line : split(batch, '\n')) {
    auto fields = split(line, ';');
    if (fields.size() != 4) throw std::invalid_argument("malformed record: " + line);
    Record record;
    record.device = fields[0];
    record.metric = to_metric(fields[1]);
    record.value = std::stod(fields[2]);
    record.timestamp = std::stoll(fields[3]);
    records.push_back(record);
  }
  return records;
}
