// Exercise: Where does the time go?
// The same tool with a timer around each stage: the profile for a machine without a profiler.

#include "../scoped_timer.h"
#include "telemetry.h"
#include <cstdlib>
#include <print>

int main(int argc, char* argv[])
{
  const std::size_t lines = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 150'000;
  const auto log = generate_log(lines);

  const scoped_timer total{"total"};
  const auto records = [&] {
    const scoped_timer timer{"parse"};
    return parse(log);
  }();
  const auto unique = [&] {
    const scoped_timer timer{"remove_duplicates"};
    return remove_duplicates(records);
  }();
  const auto reports = [&] {
    const scoped_timer timer{"analyze"};
    return analyze(unique);
  }();
  const auto text = [&] {
    const scoped_timer timer{"format"};
    return format(reports);
  }();
  std::print("{}", text);
}
