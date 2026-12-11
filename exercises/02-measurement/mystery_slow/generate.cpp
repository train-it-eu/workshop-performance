#include "telemetry.h"
#include <format>
#include <random>

std::vector<std::string> generate_log(std::size_t lines)
{
  std::mt19937_64 gen{2026};
  std::uniform_int_distribution<std::uint32_t> channel{1, 64};
  std::normal_distribution<double> value{20.0, 4.0};
  std::bernoulli_distribution resent{0.02};

  std::vector<std::string> log;
  log.reserve(lines);
  std::uint64_t id = 100'000;
  std::uint64_t timestamp = 0;
  while (log.size() < lines) {
    // about one message in fifty arrives twice
    if (!log.empty() && resent(gen)) {
      log.push_back(log[log.size() - 1 - gen() % std::min<std::size_t>(log.size(), 100)]);
      continue;
    }
    timestamp += gen() % 5;
    log.push_back(std::format("{};{};{};{:.3f}", id++, channel(gen), timestamp, value(gen)));
  }
  return log;
}
