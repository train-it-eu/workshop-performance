#include "record.h"
#include <format>
#include <random>

// A day of a plant: mostly temperatures, some pressures, a little humidity, and
// now and then an error code or a line the gateway garbled.
std::vector<std::string> generate_log(std::size_t lines)
{
  std::vector<std::string> log;
  log.reserve(lines);
  std::mt19937 gen{42};
  std::uint64_t timestamp = 1'702'000'000;
  for (std::size_t i = 0; i < lines; ++i) {
    timestamp += gen() % 3;
    const unsigned dice = gen() % 1000;
    const unsigned channel = gen() % 64;
    if (dice < 880)
      log.push_back(std::format("{},T{},{}", timestamp, channel, 2000 + static_cast<int>(gen() % 600) - 300));
    else if (dice < 970)
      log.push_back(std::format("{},P{},{}", timestamp, channel, 100000 + gen() % 2000));
    else if (dice < 995)
      log.push_back(std::format("{},H{},{}", timestamp, channel, 4000 + gen() % 1500));
    else if (dice < 998)
      log.push_back(std::format("{},E{},{}", timestamp, channel, gen() % 16));
    else
      log.push_back(std::format("{},T{};{}", timestamp, channel, gen() % 100));
  }
  return log;
}
