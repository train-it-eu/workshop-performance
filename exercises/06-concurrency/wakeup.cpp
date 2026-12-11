// What it costs to hand work to a thread that is asleep, compared to one that is spinning.
//   taskset -c 6-9 ./wakeup
#include "harness.h"

#include <condition_variable>
#include <mutex>
#include <print>

namespace {

constexpr int rounds = 20'000;
constexpr auto idle_between = std::chrono::microseconds(200);  // long enough for the waiter to go to sleep

struct Result {
  double notify_p50, wake_p50, wake_p99;
};

void pause_for(std::chrono::microseconds time)
{
  const auto until = std::chrono::steady_clock::now() + time;
  while (std::chrono::steady_clock::now() < until) _mm_pause();
}

Result report(std::vector<std::uint64_t>& notify, std::vector<std::uint64_t>& wake)
{
  const double ticks = bench::tsc_ticks_per_ns();
  return {static_cast<double>(bench::quantile(notify, 0.5)) / ticks,
          static_cast<double>(bench::quantile(wake, 0.5)) / ticks,
          static_cast<double>(bench::quantile(wake, 0.99)) / ticks};
}

// The waiter sleeps in a condition variable.
Result condition_variable()
{
  std::mutex mutex;
  std::condition_variable cv;
  std::uint64_t sent_at = 0;  // 0: nothing to do
  std::atomic<int> handled = 0;
  std::vector<std::uint64_t> notify, wake;
  bench::run_threads(2, [&](int t) {
    if (t == 0)
      for (int i = 0; i < rounds; ++i) {
        pause_for(idle_between);
        const auto start = __rdtsc();
        {
          const std::lock_guard lock(mutex);
          sent_at = start;
        }
        cv.notify_one();
        notify.push_back(__rdtsc() - start);
        while (handled.load() != i + 1) _mm_pause();
      }
    else
      for (int i = 0; i < rounds; ++i) {
        std::unique_lock lock(mutex);
        cv.wait(lock, [&] { return sent_at != 0; });
        wake.push_back(__rdtsc() - sent_at);
        sent_at = 0;
        handled.store(i + 1);
      }
  });
  return report(notify, wake);
}

// The waiter sleeps in std::atomic::wait (a futex on Linux).
Result atomic_wait()
{
  std::atomic<std::uint64_t> sent_at = 0;
  std::atomic<int> handled = 0;
  std::vector<std::uint64_t> notify, wake;
  bench::run_threads(2, [&](int t) {
    if (t == 0)
      for (int i = 0; i < rounds; ++i) {
        pause_for(idle_between);
        const auto start = __rdtsc();
        sent_at.store(start);
        sent_at.notify_one();
        notify.push_back(__rdtsc() - start);
        while (handled.load() != i + 1) _mm_pause();
      }
    else
      for (int i = 0; i < rounds; ++i) {
        sent_at.wait(0);
        wake.push_back(__rdtsc() - sent_at.load());
        sent_at.store(0);
        handled.store(i + 1);
      }
  });
  return report(notify, wake);
}

// The waiter never sleeps: it burns a core polling.
Result spinning()
{
  alignas(64) std::atomic<std::uint64_t> sent_at = 0;
  alignas(64) std::atomic<int> handled = 0;
  std::vector<std::uint64_t> notify, wake;
  bench::run_threads(2, [&](int t) {
    if (t == 0)
      for (int i = 0; i < rounds; ++i) {
        pause_for(idle_between);
        const auto start = __rdtsc();
        sent_at.store(start, std::memory_order_release);
        notify.push_back(__rdtsc() - start);
        while (handled.load() != i + 1) _mm_pause();
      }
    else
      for (int i = 0; i < rounds; ++i) {
        std::uint64_t sent;
        while ((sent = sent_at.load(std::memory_order_acquire)) == 0) {}
        wake.push_back(__rdtsc() - sent);
        sent_at.store(0, std::memory_order_relaxed);
        handled.store(i + 1);
      }
  });
  return report(notify, wake);
}

void row(const char* name, Result r)
{
  std::println("{:>28} | {:14.0f} | {:14.0f} | {:14.0f}", name, r.notify_p50, r.wake_p50, r.wake_p99);
}

}  // namespace

int main()
{
  std::println("{:>28} | {:>14} | {:>14} | {:>14}", "ns", "sender pays", "wake-up median", "wake-up 99%");
  row("std::condition_variable", condition_variable());
  row("std::atomic::wait", atomic_wait());
  row("spinning waiter", spinning());
}
