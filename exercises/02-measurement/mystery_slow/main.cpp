// Exercise: Where does the time go?
//
// This tool turns a telemetry log into a per-channel report. It was fast enough on the
// test bench, and it is too slow for the logs coming from the field.
//
// Before you run anything: read the code and write down the function you expect to be
// the most expensive. Then profile the program, compare the profile with what you wrote
// down, make the program faster, and prove with a measurement that it is.

#include "telemetry.h"
#include <chrono>
#include <cstdlib>
#include <print>

int main(int argc, char* argv[])
{
  const std::size_t lines = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 150'000;
  const auto log = generate_log(lines);

  const auto start = std::chrono::steady_clock::now();
  const auto records = parse(log);
  const auto unique = remove_duplicates(records);
  const auto reports = analyze(unique);
  const auto text = format(reports);
  const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

  std::print("{}", text);
  std::println("{} lines, {} unique messages, {:.3f} s", log.size(), unique.size(), elapsed.count());
}
