// Throughput of one shared counter behind different synchronisation primitives.
//   taskset -c 2-5 ./sync_primitives [--quick] [private_work] [thread counts...]
// private_work: xorshift steps every thread does on its own between two critical sections.
// --quick: the best of 3 runs of 2 million increments instead of 7 of 8 million, for showing it live
//   (about 10 times faster); the slides' numbers come from the full run.
#include "harness.h"
#include "spinlock.h"

#include <cstdlib>
#include <string_view>
#include <mutex>
#include <print>
#include <shared_mutex>

namespace {

int private_work = 0;

std::uint64_t outside(std::uint64_t x)
{
  for (int i = 0; i < private_work; ++i) x = bench::xorshift(x);
  return x;
}

template<typename Lock>
double locked(int threads, std::uint64_t operations)
{
  Lock lock;
  alignas(64) std::uint64_t counter = 0;
  alignas(64) std::atomic<std::uint64_t> sink = 0;
  const auto time = bench::run_threads(threads, [&](int t) {
    std::uint64_t x = static_cast<std::uint64_t>(t) + 1;
    for (std::uint64_t i = 0; i < operations; ++i) {
      x = outside(x);
      lock.lock();
      ++counter;
      lock.unlock();
    }
    sink += x;
  });
  if (counter != operations * static_cast<std::uint64_t>(threads)) std::println("LOST INCREMENTS");
  return time.count();
}

double fetch_add(int threads, std::uint64_t operations)
{
  alignas(64) std::atomic<std::uint64_t> counter = 0;
  alignas(64) std::atomic<std::uint64_t> sink = 0;
  return bench::run_threads(threads, [&](int t) {
           std::uint64_t x = static_cast<std::uint64_t>(t) + 1;
           for (std::uint64_t i = 0; i < operations; ++i) {
             x = outside(x);
             counter.fetch_add(1);
           }
           sink += x;
         })
    .count();
}

double cas_loop(int threads, std::uint64_t operations)
{
  alignas(64) std::atomic<std::uint64_t> counter = 0;
  alignas(64) std::atomic<std::uint64_t> sink = 0;
  return bench::run_threads(threads, [&](int t) {
           std::uint64_t x = static_cast<std::uint64_t>(t) + 1;
           for (std::uint64_t i = 0; i < operations; ++i) {
             x = outside(x);
             auto expected = counter.load(std::memory_order_relaxed);
             while (!counter.compare_exchange_weak(expected, expected + 1)) {}
           }
           sink += x;
         })
    .count();
}

}  // namespace

int main(int argc, char** argv)
{
  int first = 1;
  const bool quick = argc > 1 && std::string_view(argv[1]) == "--quick";
  if (quick) ++first;
  const int repetitions = quick ? 3 : 7;
  const std::uint64_t total_operations = quick ? 2'000'000 : 8'000'000;
  if (argc > first) private_work = std::atoi(argv[first]);
  std::vector<int> thread_counts;
  for (int i = first + 1; i < argc; ++i) thread_counts.push_back(std::atoi(argv[i]));
  if (thread_counts.empty()) thread_counts = {1, 2, 3, 4};

  struct Row {
    const char* name;
    double (*run)(int, std::uint64_t);
  };
  const Row rows[] = {{"std::mutex", locked<std::mutex>},
                      {"std::shared_mutex", locked<std::shared_mutex>},
                      {"spinlock, naive", locked<SpinlockNaive>},
                      {"spinlock, pause", locked<SpinlockPause>},
                      {"spinlock, backoff", locked<SpinlockBackoff>},
                      {"fetch_add", fetch_add},
                      {"CAS loop", cas_loop}};

  std::println("million increments per second, all threads together ({} steps of private work between)",
               private_work);
  std::print("{:>18}", "threads");
  for (const int threads : thread_counts) std::print(" | {:>7}", threads);
  std::println("");
  for (const auto& row : rows) {
    std::print("{:>18}", row.name);
    for (const int threads : thread_counts) {
      const std::uint64_t operations =
        total_operations / static_cast<std::uint64_t>(1 + private_work / 4) / static_cast<std::uint64_t>(threads);
      const double seconds = bench::best_of(repetitions, [&] { return row.run(threads, operations); });
      std::print(" | {:7.1f}", static_cast<double>(operations) * threads / seconds / 1e6);
    }
    std::println("");
  }
}
