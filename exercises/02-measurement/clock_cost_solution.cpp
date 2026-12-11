// Exercise: What does the clock cost?
// Solution

#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <print>
#include <string_view>
#include <type_traits>
#include <vector>

// --- the clocks of the standard library ---------------------------------------------

struct gaps {
  std::chrono::nanoseconds smallest;
  std::chrono::nanoseconds median;
  std::size_t zero_gaps;  // two consecutive readings returned the same value
};

template<typename Clock>
gaps measure(int readings = 1'000'000)
{
  std::vector<std::chrono::nanoseconds> all;
  all.reserve(static_cast<std::size_t>(readings));
  auto previous = Clock::now();
  for (int i = 0; i < readings; ++i) {
    const auto now = Clock::now();
    all.push_back(now - previous);
    previous = now;
  }
  std::ranges::sort(all);
  return {.smallest = all.front(),  // std::numeric_limits is not specialized for a duration:
          .median = all[all.size() / 2],  // its max() is duration{}, which is 0
          .zero_gaps = static_cast<std::size_t>(std::ranges::count(all, std::chrono::nanoseconds{0}))};
}

template<typename Clock>
void report(std::string_view name)
{
  const gaps g = measure<Clock>();
  std::println("{:<22} smallest gap {:>5}, median gap {:>5}, tick {:>4}, steady: {}", name, g.smallest, g.median,
               std::chrono::duration_cast<std::chrono::nanoseconds>(typename Clock::duration{1}), Clock::is_steady);
}

// The clock steady_clock reads, asked for with a real system call instead of the vDSO.
struct syscall_clock {
  using duration = std::chrono::nanoseconds;
  using time_point = std::chrono::time_point<syscall_clock>;
  static constexpr bool is_steady = true;
  static time_point now()
  {
    timespec ts;
    syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts);
    return time_point{std::chrono::seconds{ts.tv_sec} + std::chrono::nanoseconds{ts.tv_nsec}};
  }
};

// --- the counter the clocks are built on --------------------------------------------

// How many nanoseconds one tick of the time stamp counter takes on this machine.
double tsc_tick_ns()
{
  using namespace std::chrono;
  const auto t0 = steady_clock::now();
  const std::uint64_t c0 = __rdtsc();
  while (steady_clock::now() - t0 < 50ms) {}
  const std::uint64_t c1 = __rdtsc();
  const auto t1 = steady_clock::now();
  return duration<double, std::nano>(t1 - t0).count() / static_cast<double>(c1 - c0);
}

template<typename Read>
void report_tsc(std::string_view name, Read read, double tick_ns, int readings = 1'000'000)
{
  std::vector<std::uint64_t> all;
  all.reserve(static_cast<std::size_t>(readings));
  std::uint64_t previous = read();
  for (int i = 0; i < readings; ++i) {
    const std::uint64_t now = read();
    all.push_back(now - previous);
    previous = now;
  }
  std::ranges::sort(all);
  std::println("{:<22} smallest gap {:>3.0f}ns, median gap {:>3.0f}ns", name, static_cast<double>(all.front()) * tick_ns,
               static_cast<double>(all[all.size() / 2]) * tick_ns);
}

int main()
{
  using namespace std::chrono;
  report<steady_clock>("steady_clock");
  report<system_clock>("system_clock");
  report<high_resolution_clock>("high_resolution_clock");
  report<syscall_clock>("a real system call");
  std::println("high_resolution_clock is {}",
               std::is_same_v<high_resolution_clock, system_clock>   ? "system_clock"
               : std::is_same_v<high_resolution_clock, steady_clock> ? "steady_clock"
                                                                     : "a type of its own");

  const double tick_ns = tsc_tick_ns();
  std::println("\none tick of the time stamp counter: {:.4f} ns ({:.2f} GHz)", tick_ns, 1.0 / tick_ns);
  report_tsc("rdtsc", [] { return __rdtsc(); }, tick_ns);
  report_tsc("rdtscp", [] { unsigned cpu; return __rdtscp(&cpu); }, tick_ns);
  report_tsc("lfence; rdtsc", [] { _mm_lfence(); return __rdtsc(); }, tick_ns);
  report_tsc("rdtscp; lfence", [] { unsigned cpu; const auto t = __rdtscp(&cpu); _mm_lfence(); return t; }, tick_ns);
}
