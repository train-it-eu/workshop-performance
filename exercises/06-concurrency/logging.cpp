// What one log line costs the thread that writes it.
//   taskset -c 6-7 ./logging
#include "harness.h"
#include "spsc_ring.h"

#include <cstdio>
#include <format>
#include <print>

#include <fcntl.h>
#include <unistd.h>

namespace {

constexpr int lines = 500'000;

struct Result {
  double p50, p99, p999, max;
};

Result summarize(std::vector<std::uint64_t>& ticks)
{
  const auto ns = [&](double q) { return static_cast<double>(bench::quantile(ticks, q)) / bench::tsc_ticks_per_ns(); };
  return {ns(0.5), ns(0.99), ns(0.999), ns(1.0)};
}

// A little work between two log lines, so that the hot thread is not only logging.
std::uint64_t work(std::uint64_t x)
{
  for (int i = 0; i < 200; ++i) x = bench::xorshift(x);
  return x;
}

// Format on the hot thread, into a stdio buffer that is written out when it fills up.
Result formatted_buffered(const char* path)
{
  std::FILE* const file = std::fopen(path, "w");
  std::vector<std::uint64_t> ticks;
  ticks.reserve(lines);
  bench::pin_to(0);
  std::uint64_t x = 1;
  for (int i = 0; i < lines; ++i) {
    x = work(x);
    const auto start = __rdtsc();
    std::println(file, "frame {} checksum {:#018x} latency {:.3f} ms", i, x, static_cast<double>(x % 1000) / 1e3);
    ticks.push_back(__rdtsc() - start);
  }
  std::fclose(file);
  return summarize(ticks);
}

// Format on the hot thread and hand every line to the kernel.
Result formatted_unbuffered(const char* path)
{
  const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  std::vector<std::uint64_t> ticks;
  ticks.reserve(lines);
  bench::pin_to(0);
  std::uint64_t x = 1;
  char buffer[128];
  for (int i = 0; i < lines; ++i) {
    x = work(x);
    const auto start = __rdtsc();
    const auto out = std::format_to_n(buffer, sizeof(buffer), "frame {} checksum {:#018x} latency {:.3f} ms\n", i, x,
                                      static_cast<double>(x % 1000) / 1e3);
    if (::write(fd, buffer, static_cast<std::size_t>(out.out - buffer)) < 0) std::abort();
    ticks.push_back(__rdtsc() - start);
  }
  ::close(fd);
  return summarize(ticks);
}

// The hot thread only copies the arguments into a ring; a logger thread formats and writes.
struct Record {
  int frame;
  std::uint64_t checksum;
  double latency;
};

Result deferred(const char* path)
{
  std::FILE* const file = std::fopen(path, "w");
  RingCached<Record> ring(65536);
  std::atomic<bool> done = false;
  std::vector<std::uint64_t> ticks;
  ticks.reserve(lines);
  {
    std::jthread logger([&] {
      bench::pin_to(1);
      Record r;
      for (;;) {
        if (ring.try_pop(r))
          std::println(file, "frame {} checksum {:#018x} latency {:.3f} ms", r.frame, r.checksum, r.latency);
        else if (done.load(std::memory_order_acquire))
          break;
        else
          _mm_pause();
      }
    });
    bench::pin_to(0);
    std::uint64_t x = 1;
    int dropped = 0;
    for (int i = 0; i < lines; ++i) {
      x = work(x);
      const auto start = __rdtsc();
      if (!ring.try_push({i, x, static_cast<double>(x % 1000) / 1e3})) ++dropped;  // never wait for the logger
      ticks.push_back(__rdtsc() - start);
    }
    done.store(true, std::memory_order_release);
    if (dropped) std::println("dropped {} lines", dropped);
  }
  std::fclose(file);
  return summarize(ticks);
}

void row(const char* name, Result r)
{
  std::println("{:>36} | {:8.0f} | {:8.0f} | {:8.0f} | {:10.0f}", name, r.p50, r.p99, r.p999, r.max);
}

}  // namespace

int main(int argc, char** argv)
{
  const char* const path = argc > 1 ? argv[1] : "/tmp/hot_path.log";
  std::println("{:>36} | {:>8} | {:>8} | {:>8} | {:>10}", "ns per log line, on the hot thread", "median", "99%", "99.9%",
               "max");
  row("format + buffered stdio", formatted_buffered(path));
  row("format + write() per line", formatted_unbuffered(path));
  row("copy the arguments to a ring", deferred(path));
  std::remove(path);
}
