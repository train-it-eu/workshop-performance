// Shared helpers for the multi-threaded measurements of chapter 6.
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <latch>
#include <thread>
#include <vector>

#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <x86intrin.h>

namespace bench {

// The CPUs this process may run on (`taskset -c 6-9 ./program` leaves four).
inline std::vector<int> allowed_cpus()
{
  static const std::vector<int> cpus = [] {
    cpu_set_t set;
    CPU_ZERO(&set);
    sched_getaffinity(0, sizeof(set), &set);
    std::vector<int> result;
    for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu)
      if (CPU_ISSET(cpu, &set)) result.push_back(cpu);
    return result;
  }();
  return cpus;
}

// Pins the calling thread to one allowed CPU. More threads than CPUs wrap around: oversubscription.
inline void pin_to(int index)
{
  const auto cpus = allowed_cpus();
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(cpus[static_cast<std::size_t>(index) % cpus.size()], &set);
  pthread_setaffinity_np(pthread_self(), sizeof(set), &set);
}

// Starts `threads` pinned threads together, runs work(thread_index) in each, returns the wall time.
template<typename Work>
std::chrono::duration<double> run_threads(int threads, Work work)
{
  std::latch ready(threads);
  std::atomic<bool> go = false;
  std::chrono::steady_clock::time_point start;
  {
    std::vector<std::jthread> pool;
    for (int t = 0; t < threads; ++t)
      pool.emplace_back([&, t] {
        pin_to(t);
        ready.count_down();
        while (!go.load(std::memory_order_acquire)) _mm_pause();
        work(t);
      });
    ready.wait();
    start = std::chrono::steady_clock::now();
    go.store(true, std::memory_order_release);
  }  // joins
  return std::chrono::steady_clock::now() - start;
}

// The same, but returns the CPU time of the slowest thread instead of the wall time: what the
// wall time would be on a machine that runs nothing else. Use it when the host is shared.
template<typename Work>
std::chrono::duration<double> run_threads_cpu(int threads, Work work)
{
  std::vector<double> seconds(static_cast<std::size_t>(threads));
  run_threads(threads, [&](int t) {
    timespec begin, end;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &begin);
    work(t);
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &end);
    seconds[static_cast<std::size_t>(t)] =
      static_cast<double>(end.tv_sec - begin.tv_sec) + 1e-9 * static_cast<double>(end.tv_nsec - begin.tv_nsec);
  });
  return std::chrono::duration<double>(std::ranges::max(seconds));
}

// The best of several runs: on a machine that is doing other things, the minimum is the measurement.
template<typename Run>
double best_of(int repetitions, Run run)
{
  double best = run();
  for (int i = 1; i < repetitions; ++i) best = std::min(best, run());
  return best;
}

// The q-quantile (0..1) of a set of samples; sorts them.
template<typename T>
T quantile(std::vector<T>& samples, double q)
{
  std::ranges::sort(samples);
  return samples[std::min(samples.size() - 1, static_cast<std::size_t>(q * static_cast<double>(samples.size())))];
}

// A cheap, private amount of work nobody can optimize away.
inline std::uint64_t xorshift(std::uint64_t x)
{
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return x;
}

inline double tsc_ticks_per_ns()
{
  static const double ratio = [] {
    const auto t0 = std::chrono::steady_clock::now();
    const auto c0 = __rdtsc();
    while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(50)) {}
    const auto c1 = __rdtsc();
    const std::chrono::duration<double, std::nano> ns = std::chrono::steady_clock::now() - t0;
    return static_cast<double>(c1 - c0) / ns.count();
  }();
  return ratio;
}

}  // namespace bench
