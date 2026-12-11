// Exercise: A log that keeps up
//
// A controller writes one line per event to a log file. At 20 000 events a second the logging
// takes a visible share of a core, and somebody proposed to log less.
//
// Make event_log faster instead. Its interface stays; the file must contain exactly the same
// text when the program ends normally. The benchmark writes 200 000 events and reports the
// time per event. Run it from a directory on a real disk.
// Measure before and after, and say what a crash would now lose.
//
// Solution

#include <benchmark/benchmark.h>
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <vector>

// Two changes. '\n' instead of std::endl: the stream called write() once per line, now the
// C library calls it once per full buffer. std::to_chars() instead of operator<<: no locale, no
// virtual calls, no stream state, and the same digits (general format, six significant digits
// is what operator<< prints by default).
// The price: after a crash the last, not yet written part of the buffer is missing from the file.
class event_log {
  std::FILE* out_;
  std::vector<char> buffer_;

  static char* put(char* to, std::string_view text) { return std::ranges::copy(text, to).out; }
public:
  explicit event_log(const char* path) : out_(std::fopen(path, "w")), buffer_(1 << 16)
  {
    std::setvbuf(out_, buffer_.data(), _IOFBF, buffer_.size());   // 64 KiB instead of 4
  }
  event_log(const event_log&) = delete;
  event_log& operator=(const event_log&) = delete;
  ~event_log() { std::fclose(out_); }   // writes what is left in the buffer

  void write(std::uint64_t timestamp, std::string_view source, int code, double value)
  {
    char head[32];
    char* p = std::to_chars(head, head + 24, timestamp).ptr;
    p = put(p, " [");
    std::fwrite(head, 1, static_cast<std::size_t>(p - head), out_);
    std::fwrite(source.data(), 1, source.size(), out_);

    char tail[64];
    p = put(tail, "] code=");
    p = std::to_chars(p, tail + 24, code).ptr;
    p = put(p, " value=");
    p = std::to_chars(p, tail + 60, value, std::chars_format::general, 6).ptr;
    *p++ = '\n';
    std::fwrite(tail, 1, static_cast<std::size_t>(p - tail), out_);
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
