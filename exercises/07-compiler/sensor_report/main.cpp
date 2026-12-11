// Exercise: Faster without touching the code
//
// sensor_report reads a sensor log and prints statistics per channel. It is seven small
// source files, written the way a code review likes them: one job per function, one
// topic per file.
//
// Make it as fast as you can WITHOUT changing a line of C++: only the flags the
// compiler and the linker are given. Measure after every change, and keep a flag only
// if it paid.
//
// usage: sensor_report [lines] [rounds]

#include "record.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <print>

report analyze(const std::vector<std::string>& log)
{
  report result;
  result.channels.resize(channel_count());
  for (const std::string& line : log) {
    record r;
    if (!parse_line(line, r) || !is_valid(r)) {
      ++result.rejected;
      continue;
    }
    accumulate(result, r);
  }
  return result;
}

int main(int argc, char* argv[])
{
  const std::size_t lines = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1'000'000;
  const int rounds = argc > 2 ? std::atoi(argv[2]) : 15;
  const auto log = generate_log(lines);

  std::vector<double> times;
  std::uint64_t result = 0;
  for (int round = 0; round < rounds; ++round) {
    const auto start = std::chrono::steady_clock::now();
    const report r = analyze(log);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    times.push_back(std::chrono::duration<double, std::nano>(elapsed).count() /
                    static_cast<double>(lines));
    result = fingerprint(r);
  }
  std::ranges::sort(times);
  std::println("{} lines, result {:016x}", lines, result);
  std::println("median of {} rounds: {:.1f} ns per line", rounds, times[times.size() / 2]);
}
