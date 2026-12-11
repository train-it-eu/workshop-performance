// Exercise: The allocations of a hot loop
//
// A collector receives telemetry as text lines, a million a second:
//
//   station=north-ridge-07;sensor=temperature-probe-3;value=21.375;status=within-limits
//
// For every line it needs the value, as a number. The benchmark reports the time per line and
// how many times the line made the program ask for memory.
//
// Bring the allocations per line to zero. value_of() keeps its signature, and a line may have
// any number of fields of any length. Measure before and after.

#include "alloc_count.h"
#include <benchmark/benchmark.h>
#include <charconv>
#include <string>
#include <string_view>
#include <vector>

// splits "a=1;b=2" into {"a=1", "b=2"}
std::vector<std::string> split(std::string_view line, char separator)
{
  std::vector<std::string> fields;
  while (!line.empty()) {
    const std::size_t end = line.find(separator);
    fields.emplace_back(line.substr(0, end));
    line.remove_prefix(end == std::string_view::npos ? line.size() : end + 1);
  }
  return fields;
}

double value_of(std::string_view line)
{
  const auto fields = split(line, ';');
  for (const auto& field : fields) {
    if (field.starts_with("value=")) {
      double value = 0;
      std::from_chars(field.data() + 6, field.data() + field.size(), value);
      return value;
    }
  }
  return 0;
}

void collector(benchmark::State& state)
{
  const std::string line =
    "station=north-ridge-07;sensor=temperature-probe-3;value=21.375;status=within-limits";
  const std::size_t before = allocation_count;
  for (auto _ : state) {
    benchmark::DoNotOptimize(line.data());
    benchmark::DoNotOptimize(value_of(line));
  }
  state.counters["allocations per line"] =
    static_cast<double>(allocation_count - before) / static_cast<double>(state.iterations());
}
BENCHMARK(collector);
