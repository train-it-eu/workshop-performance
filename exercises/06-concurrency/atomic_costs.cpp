// What the building blocks cost when nobody else wants them: one thread, no contention.
//   taskset -c 2 ./atomic_costs
#include "spinlock.h"

#include <benchmark/benchmark.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <thread>

namespace {

// A second thread exists, as in the real program: glibc and libstdc++ take shortcuts in a process
// that has never started one. Run with SINGLE_THREADED=1 in the environment to see them.
const std::jthread keep_alive = std::getenv("SINGLE_THREADED") ? std::jthread{} : std::jthread([](std::stop_token stop) {
  while (!stop.stop_requested()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
});

std::uint64_t plain_counter = 0;
std::atomic<std::uint64_t> atomic_counter = 0;

void plain_increment(benchmark::State& state)
{
  for (auto _ : state) {
    ++plain_counter;
    benchmark::DoNotOptimize(plain_counter);
    benchmark::ClobberMemory();
  }
}
BENCHMARK(plain_increment);

void atomic_fetch_add(benchmark::State& state)
{
  for (auto _ : state) atomic_counter.fetch_add(1);
}
BENCHMARK(atomic_fetch_add);

void atomic_fetch_add_relaxed(benchmark::State& state)
{
  for (auto _ : state) atomic_counter.fetch_add(1, std::memory_order_relaxed);
}
BENCHMARK(atomic_fetch_add_relaxed);

void atomic_cas_loop(benchmark::State& state)
{
  for (auto _ : state) {
    auto expected = atomic_counter.load(std::memory_order_relaxed);
    while (!atomic_counter.compare_exchange_weak(expected, expected + 1)) {}
  }
}
BENCHMARK(atomic_cas_loop);

void atomic_load(benchmark::State& state)
{
  for (auto _ : state) benchmark::DoNotOptimize(atomic_counter.load());
}
BENCHMARK(atomic_load);

void atomic_store_release(benchmark::State& state)
{
  std::uint64_t i = 0;
  for (auto _ : state) {
    atomic_counter.store(++i, std::memory_order_release);
    benchmark::ClobberMemory();
  }
}
BENCHMARK(atomic_store_release);

void atomic_store_seq_cst(benchmark::State& state)
{
  std::uint64_t i = 0;
  for (auto _ : state) {
    atomic_counter.store(++i);
    benchmark::ClobberMemory();
  }
}
BENCHMARK(atomic_store_seq_cst);

template<typename Lock>
void lock_unlock(benchmark::State& state)
{
  Lock lock;
  for (auto _ : state) {
    lock.lock();
    ++plain_counter;
    lock.unlock();
  }
}
BENCHMARK(lock_unlock<std::mutex>);
BENCHMARK(lock_unlock<std::shared_mutex>);
BENCHMARK(lock_unlock<SpinlockPause>);

void shared_lock_unlock(benchmark::State& state)
{
  std::shared_mutex lock;
  for (auto _ : state) {
    lock.lock_shared();
    benchmark::DoNotOptimize(plain_counter);
    lock.unlock_shared();
  }
}
BENCHMARK(shared_lock_unlock);

// A value that does not fit a register pair
struct Pair {
  std::uint64_t first, second;
};
struct Coefficients {
  double b0, b1, b2, a1, a2;
};

std::atomic<Pair> atomic_pair;
std::atomic<Coefficients> atomic_coefficients;

void atomic_16_bytes_load(benchmark::State& state)
{
  for (auto _ : state) benchmark::DoNotOptimize(atomic_pair.load());
}
BENCHMARK(atomic_16_bytes_load);

void atomic_40_bytes_load(benchmark::State& state)
{
  for (auto _ : state) benchmark::DoNotOptimize(atomic_coefficients.load());
}
BENCHMARK(atomic_40_bytes_load);

void atomic_16_bytes_store(benchmark::State& state)
{
  Pair next{};
  for (auto _ : state) {
    ++next.first;
    atomic_pair.store(next);
  }
}
BENCHMARK(atomic_16_bytes_store);

void atomic_40_bytes_store(benchmark::State& state)
{
  Coefficients next{};
  for (auto _ : state) {
    next.b0 += 1;
    atomic_coefficients.store(next);
  }
}
BENCHMARK(atomic_40_bytes_store);

// Pointers
std::shared_ptr<Coefficients> plain_shared = std::make_shared<Coefficients>();
std::atomic<std::shared_ptr<Coefficients>> atomic_shared = std::make_shared<Coefficients>();
std::atomic<Coefficients*> atomic_raw = new Coefficients{};

void raw_pointer_load(benchmark::State& state)
{
  for (auto _ : state) benchmark::DoNotOptimize(atomic_raw.load(std::memory_order_acquire));
}
BENCHMARK(raw_pointer_load);

void shared_ptr_copy(benchmark::State& state)
{
  for (auto _ : state) {
    auto copy = plain_shared;
    benchmark::DoNotOptimize(copy);
  }
}
BENCHMARK(shared_ptr_copy);

void atomic_shared_ptr_load(benchmark::State& state)
{
  for (auto _ : state) {
    auto copy = atomic_shared.load();
    benchmark::DoNotOptimize(copy);
  }
}
BENCHMARK(atomic_shared_ptr_load);

void atomic_shared_ptr_store(benchmark::State& state)
{
  const auto other = std::make_shared<Coefficients>();
  for (auto _ : state) atomic_shared.store(other);
}
BENCHMARK(atomic_shared_ptr_store);

// Threads
void thread_create_join(benchmark::State& state)
{
  for (auto _ : state) {
    std::thread worker([] {});
    worker.join();
  }
}
BENCHMARK(thread_create_join);

}  // namespace
