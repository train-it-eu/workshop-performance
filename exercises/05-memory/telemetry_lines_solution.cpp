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
//
// Solution

#include "alloc_count.h"
#include <benchmark/benchmark.h>
#include <array>
#include <charconv>
#include <memory_resource>
#include <string>
#include <string_view>
#include <vector>

// splits "a=1;b=2" into {"a=1", "b=2"}, taking all the memory it needs from `memory`
std::pmr::vector<std::pmr::string> split(std::string_view line, char separator,
                                         std::pmr::memory_resource& memory)
{
  std::pmr::vector<std::pmr::string> fields(&memory);
  while (!line.empty()) {
    const std::size_t end = line.find(separator);
    fields.emplace_back(line.substr(0, end));   // the string gets the vector's memory resource
    line.remove_prefix(end == std::string_view::npos ? line.size() : end + 1);
  }
  return fields;
}

double value_of(std::string_view line)
{
  // A buffer on the stack serves the usual line; a longer one falls back to the heap, which
  // is correct and slow. With null_memory_resource() as the upstream it would throw instead.
  std::array<std::byte, 1024> buffer;
  std::pmr::monotonic_buffer_resource arena(buffer.data(), buffer.size());
  const auto fields = split(line, ';', arena);
  for (const auto& field : fields) {
    if (field.starts_with("value=")) {
      double value = 0;
      std::from_chars(field.data() + 6, field.data() + field.size(), value);
      return value;
    }
  }
  return 0;
}   // the arena goes away here, and all the fields with it: no free() per field

// The next step, when nobody needs to own the text: the fields as views into the line.
// No copies at all, and nothing to allocate.
double value_of_views(std::string_view line)
{
  while (!line.empty()) {
    const std::size_t end = line.find(';');
    const std::string_view field = line.substr(0, end);
    if (field.starts_with("value=")) {
      double value = 0;
      std::from_chars(field.data() + 6, field.data() + field.size(), value);
      return value;
    }
    line.remove_prefix(end == std::string_view::npos ? line.size() : end + 1);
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

void collector_views(benchmark::State& state)
{
  const std::string line =
    "station=north-ridge-07;sensor=temperature-probe-3;value=21.375;status=within-limits";
  const std::size_t before = allocation_count;
  for (auto _ : state) {
    benchmark::DoNotOptimize(line.data());
    benchmark::DoNotOptimize(value_of_views(line));
  }
  state.counters["allocations per line"] =
    static_cast<double>(allocation_count - before) / static_cast<double>(state.iterations());
}
BENCHMARK(collector_views);
