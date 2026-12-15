// What the hot thread pays to read or publish a 40-byte value, with nobody in its way.
//   taskset -c 2-3 ./hot_thread_costs
#include "latest_value.h"
#include "seqlock.h"
#include "spinlock.h"

#include <benchmark/benchmark.h>

#include <mutex>
#include <shared_mutex>
#include <thread>

namespace {

struct Coefficients {
  double b0, b1, b2, a1, a2;
};

// A second thread exists, as in the real program: glibc and libstdc++ take shortcuts in a
// process that has never started one.
const std::jthread keep_alive([](std::stop_token stop) {
  while (!stop.stop_requested()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
});

Coefficients shared_value{1, 2, 3, 4, 5};

template<typename Lock>
void read_lock(benchmark::State& state)
{
  Lock lock;
  for (auto _ : state) {
    lock.lock();
    Coefficients copy = shared_value;
    lock.unlock();
    benchmark::DoNotOptimize(copy);
  }
}
BENCHMARK(read_lock<std::mutex>);
BENCHMARK(read_lock<SpinlockPause>);

void read_shared_lock(benchmark::State& state)
{
  std::shared_mutex lock;
  for (auto _ : state) {
    lock.lock_shared();
    Coefficients copy = shared_value;
    lock.unlock_shared();
    benchmark::DoNotOptimize(copy);
  }
}
BENCHMARK(read_shared_lock);

void read_try_lock_spinlock(benchmark::State& state)
{
  SpinlockPause lock;
  Coefficients copy{};
  for (auto _ : state) {
    if (lock.try_lock()) {
      copy = shared_value;
      lock.unlock();
    }
    benchmark::DoNotOptimize(copy);
  }
}
BENCHMARK(read_try_lock_spinlock);

void read_atomic_40_bytes(benchmark::State& state)
{
  std::atomic<Coefficients> value;
  for (auto _ : state) benchmark::DoNotOptimize(value.load());
}
BENCHMARK(read_atomic_40_bytes);

void read_exchanged_pointer(benchmark::State& state)
{
  ExchangedValue<Coefficients> value(shared_value);
  for (auto _ : state) value.read([](const Coefficients& c) { benchmark::DoNotOptimize(c.b0 + c.a2); });
}
BENCHMARK(read_exchanged_pointer);

void read_pointer_load(benchmark::State& state)
{
  std::atomic<const Coefficients*> current = &shared_value;
  for (auto _ : state) {
    const Coefficients* const now = current.load(std::memory_order_acquire);
    benchmark::DoNotOptimize(now->b0 + now->a2);
  }
}
BENCHMARK(read_pointer_load);

void read_atomic_shared_ptr(benchmark::State& state)
{
  std::atomic<std::shared_ptr<const Coefficients>> current = std::make_shared<const Coefficients>(shared_value);
  for (auto _ : state) {
    const auto now = current.load();
    benchmark::DoNotOptimize(now->b0 + now->a2);
  }
}
BENCHMARK(read_atomic_shared_ptr);

void read_seqlock(benchmark::State& state)
{
  SeqLock<Coefficients> value;
  for (auto _ : state) benchmark::DoNotOptimize(value.load());
}
BENCHMARK(read_seqlock);

void write_mutex(benchmark::State& state)
{
  std::mutex lock;
  Coefficients next = shared_value;
  for (auto _ : state) {
    next.b0 += 1;
    lock.lock();
    shared_value = next;
    lock.unlock();
    benchmark::ClobberMemory();
  }
}
BENCHMARK(write_mutex);

void write_atomic_40_bytes(benchmark::State& state)   // libatomic: a lock from a hidden table
{
  std::atomic<Coefficients> value;
  Coefficients next = shared_value;
  for (auto _ : state) {
    next.b0 += 1;
    value.store(next);
    benchmark::ClobberMemory();
  }
}
BENCHMARK(write_atomic_40_bytes);

void write_seqlock(benchmark::State& state)
{
  SeqLock<Coefficients> value;
  Coefficients next = shared_value;
  for (auto _ : state) {
    next.b0 += 1;
    value.store(next);
    benchmark::ClobberMemory();
  }
}
BENCHMARK(write_seqlock);

void write_double_buffer(benchmark::State& state)
{
  DoubleBuffer<Coefficients> value;
  Coefficients next = shared_value;
  for (auto _ : state) {
    next.b0 += 1;
    value.write(next);
    benchmark::ClobberMemory();
  }
}
BENCHMARK(write_double_buffer);

void write_new_pointer(benchmark::State& state)
{
  std::atomic<const Coefficients*> current = new Coefficients(shared_value);
  Coefficients next = shared_value;
  for (auto _ : state) {
    next.b0 += 1;
    delete current.exchange(new Coefficients(next), std::memory_order_acq_rel);  // no reader here: delete at once
  }
  delete current.load();
}
BENCHMARK(write_new_pointer);

}  // namespace
