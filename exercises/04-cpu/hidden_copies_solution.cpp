// Exercise: Remove the hidden copies
//
// A monitoring service keeps the recent samples of every temperature sensor, by sensor name.
// overheated() lists the sensors of one plant whose mean temperature is above a limit.
//
// It returns the right answer, and it does far more work than the answer needs.
// Make it faster without changing what it returns, and measure every change you make.
//
// Solution

#include <benchmark/benchmark.h>
#include <map>
#include <numeric>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct sensor {
  std::string unit;
  std::vector<double> samples;
};

using sensors = std::map<std::string, sensor>;  // by sensor name: "plant-2/line-5/temperature-17"

double mean(std::span<const double> samples)
{
  return std::accumulate(samples.begin(), samples.end(), 0.0) / static_cast<double>(samples.size());
}

std::vector<std::string> overheated(const sensors& all, std::string_view plant, double limit)
{
  const auto prefix = std::string(plant) + "/";
  std::vector<std::string> result;
  for (const auto& [name, s] : all) {
    if (name.starts_with(prefix) && mean(s.samples) > limit) result.push_back(name);
  }
  return result;
}

// --- the measurement --------------------------------------------------------------------

namespace {

sensors make_sensors()
{
  sensors all;
  std::mt19937 gen(42);
  std::uniform_real_distribution<double> temperature(20.0, 90.0);
  for (int plant = 0; plant < 4; ++plant) {
    for (int i = 0; i < 250; ++i) {
      sensor s{.unit = "degree Celsius", .samples = std::vector<double>(64)};
      for (auto& sample : s.samples) sample = temperature(gen);
      all.emplace("plant-" + std::to_string(plant) + "/line-" + std::to_string(i % 8) + "/temperature-" +
                    std::to_string(i),
                  std::move(s));
    }
  }
  return all;
}

void report(benchmark::State& state)
{
  const auto all = make_sensors();
  for (auto _ : state) {
    auto names = overheated(all, "plant-2", 55.0);
    benchmark::DoNotOptimize(names.data());
  }
}
BENCHMARK(report);

}  // namespace
