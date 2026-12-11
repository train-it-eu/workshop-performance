// Strong scaling of three workloads: the same total work, split over 1..N threads.
//   taskset -c 6-9 ./scaling [max_threads] [cpu] [--loop=cpu|memory|shared] [--threads=N]
// max_threads: run 1, 2, ..., max_threads threads (default: the CPUs taskset allows).
// cpu: the time is the CPU time of the slowest thread, not the wall clock: the scaling the
//   program would show on a machine that runs nothing else. Oversubscription is invisible that way.
// --loop: run only that loop (for `perf stat` of one loop); the other columns print "-".
// --threads=N: run only N threads, no speedup column (for `perf stat` of one thread count).
#include "harness.h"

#include <cstdlib>
#include <format>
#include <memory>
#include <string_view>
#include <numeric>
#include <print>

namespace {

bool cpu_time = false;

template<typename Work>
std::chrono::duration<double> run(int threads, Work work)
{
  return cpu_time ? bench::run_threads_cpu(threads, work) : bench::run_threads(threads, work);
}

constexpr std::size_t total_items = std::size_t{1} << 26;  // per array: 512 MiB of doubles

// CPU-bound: every thread computes on its own registers.
double cpu_bound(int threads)
{
  constexpr std::uint64_t total = 400'000'000;
  std::vector<std::uint64_t> results(static_cast<std::size_t>(threads) * 16);
  const auto time = run(threads, [&](int t) {
    std::uint64_t x = static_cast<std::uint64_t>(t) + 1;
    for (std::uint64_t i = 0; i < total / static_cast<std::uint64_t>(threads); ++i) x = bench::xorshift(x);
    results[static_cast<std::size_t>(t) * 16] = x;
  });
  return time.count();
}

// Memory-bound: a[i] = b[i] + c[i] over arrays far larger than any cache.
double memory_bound(int threads, double* a, const double* b, const double* c)
{
  const auto time = run(threads, [&](int t) {
    const auto chunk = total_items / static_cast<std::size_t>(threads);
    const auto first = chunk * static_cast<std::size_t>(t);
    for (int pass = 0; pass < 2; ++pass)
      for (std::size_t i = first; i < first + chunk; ++i) a[i] = b[i] + c[i];
  });
  return time.count();
}

// Shared data: the same computation as cpu_bound, reporting progress to one shared counter.
double shared_data(int threads)
{
  constexpr std::uint64_t total = 80'000'000;
  std::atomic<std::uint64_t> progress = 0;
  std::vector<std::uint64_t> results(static_cast<std::size_t>(threads) * 16);
  const auto time = run(threads, [&](int t) {
    std::uint64_t x = static_cast<std::uint64_t>(t) + 1;
    for (std::uint64_t i = 0; i < total / static_cast<std::uint64_t>(threads); ++i) {
      x = bench::xorshift(x);
      progress.fetch_add(1, std::memory_order_relaxed);
    }
    results[static_cast<std::size_t>(t) * 16] = x;
  });
  return time.count();
}

}  // namespace

int main(int argc, char** argv)
{
  int max_threads = static_cast<int>(bench::allowed_cpus().size());
  int only_threads = 0;
  bool run_loop[3] = {true, true, true};
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "cpu") cpu_time = true;
    else if (arg.starts_with("--threads=")) only_threads = std::atoi(arg.data() + 10);
    else if (arg.starts_with("--loop=")) {
      const auto loop = arg.substr(7);
      run_loop[0] = loop == "cpu";
      run_loop[1] = loop == "memory";
      run_loop[2] = loop == "shared";
      if (!run_loop[0] && !run_loop[1] && !run_loop[2]) {
        std::println(stderr, "--loop= takes cpu, memory or shared");
        return 1;
      }
    }
    else max_threads = std::atoi(argv[i]);
  }
  const std::unique_ptr<double[]> a(new double[total_items]), b(new double[total_items]), c(new double[total_items]);
  std::fill_n(a.get(), total_items, 0.0);  // touch every page before measuring
  std::fill_n(b.get(), total_items, 1.0);
  std::fill_n(c.get(), total_items, 2.0);

  const auto measure = [&](int loop, int threads) {
    if (!run_loop[loop]) return 0.0;
    switch (loop) {
      case 0: return bench::best_of(5, [&] { return cpu_bound(threads); });
      case 1: return bench::best_of(5, [&] { return memory_bound(threads, a.get(), b.get(), c.get()); });
      default: return bench::best_of(5, [&] { return shared_data(threads); });
    }
  };
  const auto cell = [](double time, double base) {
    if (time == 0.0) return std::format("{:>18}", "-");
    if (base == 0.0) return std::format("{:8.3f} s {:>7}", time, "");
    return std::format("{:8.3f} s {:6.2f}x", time, base / time);
  };

  std::println("{:>7} | {:>18} | {:>18} | {:>18}", "threads", "cpu-bound", "memory-bound", "shared counter");
  double base[3] = {};
  const int first = only_threads > 0 ? only_threads : 1;
  const int last = only_threads > 0 ? only_threads : max_threads;
  for (int threads = first; threads <= last; ++threads) {
    const double times[3] = {measure(0, threads), measure(1, threads), measure(2, threads)};
    if (threads == 1) std::ranges::copy(times, base);
    std::println("{:7} | {} | {} | {}", threads, cell(times[0], base[0]), cell(times[1], base[1]),
                 cell(times[2], base[2]));
  }
}
