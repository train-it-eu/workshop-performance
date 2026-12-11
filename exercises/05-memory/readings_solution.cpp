// Exercise: A smaller reading
//
// A monitoring station keeps the last ten million readings in memory and computes the mean of
// the valid ones many times a second. The loop is as simple as it gets, and it is still slow.
//
// Make mean_of_valid() faster WITHOUT touching its code, or the code of the benchmark:
// change only the definition of `reading`. Every value that can occur must still fit:
//   - there are at most 10 000 sensors, and five units
//   - a reading is accurate to three significant digits
//   - timestamps are milliseconds since 1970
// Measure before and after, and explain the factor you got.
//
// Solution

#include "common.h"
#include <benchmark/benchmark.h>
#include <cstdint>
#include <vector>

enum class unit : std::uint8_t { celsius, pascal, volt, ampere, percent };   // 1 byte, not 4
enum class status : std::uint8_t { ok, warning, failed, offline };

struct reading {                // 56 bytes before, 16 now: four readings in a cache line
  std::uint64_t timestamp_ms;   // the largest alignment first
  float value;                  // three significant digits: a float has seven
  std::uint16_t sensor;         // at most 10 000 sensors
  unit measured_in;
  status state : 2;             // the flags and the status share the last byte
  bool valid : 1;
  bool calibrated : 1;
};
static_assert(sizeof(reading) == 16);

double mean_of_valid(const std::vector<reading>& readings)
{
  double total = 0;
  std::size_t count = 0;
  for (const reading& r : readings) {
    total += r.valid ? static_cast<double>(r.value) : 0.0;
    count += r.valid;
  }
  return total / static_cast<double>(count);
}

void station(benchmark::State& state)
{
  std::vector<reading> readings(10'000'000);
  fast_rng rng;
  std::uint64_t now = 1'765'188'930'000;
  for (reading& r : readings) {
    r.valid = rng() % 16 != 0;
    r.value = static_cast<float>(rng() % 1000) / 8.0f;
    r.measured_in = static_cast<unit>(rng() % 5);
    r.sensor = static_cast<std::uint16_t>(rng() % 10'000);
    r.state = static_cast<status>(rng() % 4);
    r.timestamp_ms = now++;
    r.calibrated = rng() % 2 != 0;
  }
  for (auto _ : state) {
    benchmark::DoNotOptimize(readings.data());
    benchmark::DoNotOptimize(mean_of_valid(readings));
  }
  state.counters["bytes per reading"] = sizeof(reading);
}
BENCHMARK(station)->Unit(benchmark::kMillisecond);
