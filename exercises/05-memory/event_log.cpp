// Exercise: A log that keeps up
//
// A controller writes one line per event to a log file. At 20 000 events a second the logging
// takes a visible share of a core, and somebody proposed to log less.
//
// Make event_log faster instead. Its interface stays; the file must contain exactly the same
// text when the program ends normally. The benchmark writes 200 000 events and reports the
// time per event. Run it from a directory on a real disk.
// Measure before and after, and say what a crash would now lose.

#include <benchmark/benchmark.h>
#include <cstdint>
#include <fstream>
#include <string_view>

class event_log {
  std::ofstream out_;
public:
  explicit event_log(const char* path) : out_(path) {}

  void write(std::uint64_t timestamp, std::string_view source, int code, double value)
  {
    out_ << timestamp << " [" << source << "] code=" << code << " value=" << value
         << std::endl;
  }
};

void controller(benchmark::State& state)
{
  constexpr int events = 200'000;
  for (auto _ : state) {
    event_log log("events.log");
    for (int i = 0; i < events; ++i)
      log.write(1'765'188'930'000 + i, "valve-controller", i % 17, 20.5 + i % 10);
  }
  state.counters["ns per event"] = benchmark::Counter(
    events, benchmark::Counter::kIsIterationInvariantRate | benchmark::Counter::kInvert);
}
BENCHMARK(controller)->Unit(benchmark::kMillisecond)->UseRealTime();
