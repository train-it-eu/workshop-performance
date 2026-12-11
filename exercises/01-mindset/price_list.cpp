// The price list: what the basic operations of a program cost on this machine.
//
// Every benchmark measures one operation as a chain, where the next operation cannot
// start before the previous one has finished, so the number is the latency of one
// operation and not the throughput of many.
//
//   taskset -c 2 ./price_list

#include <benchmark/benchmark.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdint>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <mutex>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

// Somebody reads the value, and it stays in a register: no trip through memory is added.
[[gnu::always_inline]] inline void in_register(std::uint64_t& value)
{
  asm volatile("" : "+r"(value));
}

// --- the CPU ---------------------------------------------------------------------------

void add(benchmark::State& state)
{
  std::uint64_t x = 1, y = 3;
  in_register(y);
  for (auto _ : state) {
    x += y;
    in_register(x);
  }
}
BENCHMARK(add);

void multiply(benchmark::State& state)
{
  std::uint64_t x = 1, y = 3;
  in_register(y);
  for (auto _ : state) {
    x *= y;
    in_register(x);
  }
}
BENCHMARK(multiply);

void divide(benchmark::State& state)
{
  std::uint64_t x = ~std::uint64_t{0}, y = 3;
  in_register(y);
  for (auto _ : state) {
    x = x / y + 0xffff'ffff'0000'0000;
    in_register(x);
  }
}
BENCHMARK(divide);

// The cost of a branch the CPU cannot predict: the same loop over the same values, shuffled and sorted.
void branch(benchmark::State& state)
{
  std::vector<std::uint32_t> values(1 << 16);
  std::mt19937 gen{2026};
  for (auto& v : values) v = gen() % 1000;
  if (state.range(0) == 1) std::ranges::sort(values);
  std::size_t i = 0;
  std::uint64_t above = 0, below = 0;
  for (auto _ : state) {
    if (values[i] < 500) {
      benchmark::DoNotOptimize(++below);
    } else {
      benchmark::DoNotOptimize(above += 3);
    }
    i = (i + 1) & (values.size() - 1);
  }
  state.SetLabel(state.range(0) == 1 ? "predictable" : "unpredictable");
}
BENCHMARK(branch)->Arg(1)->Arg(0);

// --- the memory -------------------------------------------------------------------------

// Every entry holds the index of the next one to read, in a random order through the whole table.
std::vector<std::uint32_t> make_chain(std::size_t entries)
{
  std::vector<std::uint32_t> order(entries);
  std::iota(order.begin(), order.end(), 0u);
  std::shuffle(order.begin(), order.end(), std::mt19937{2026});
  std::vector<std::uint32_t> table(entries);
  for (std::size_t i = 0; i < entries; ++i) table[order[i]] = order[(i + 1) % entries];
  return table;
}

void read_memory(benchmark::State& state)
{
  const auto kib = static_cast<std::size_t>(state.range(0));
  static std::map<std::size_t, std::vector<std::uint32_t>> tables;  // built once per size
  auto& table = tables[kib];
  if (table.empty()) table = make_chain(kib * 1024 / sizeof(std::uint32_t));
  std::uint32_t at = 0;
  for (auto _ : state) {
    at = table[at];
    benchmark::DoNotOptimize(at);
  }
  state.SetLabel(kib < 1024 ? std::to_string(kib) + " KiB" : std::to_string(kib / 1024) + " MiB");
}
BENCHMARK(read_memory)->Arg(16)->Arg(1024)->Arg(16 * 1024)->Arg(256 * 1024);

void allocate_and_free(benchmark::State& state)
{
  for (auto _ : state) {
    void* p = std::malloc(64);
    benchmark::DoNotOptimize(p);
    std::free(p);
  }
}
BENCHMARK(allocate_and_free);

// --- the operating system ---------------------------------------------------------------

void lock_and_unlock(benchmark::State& state)
{
  std::mutex mutex;
  for (auto _ : state) {
    mutex.lock();
    benchmark::DoNotOptimize(&mutex);
    mutex.unlock();
  }
}
BENCHMARK(lock_and_unlock);

void system_call(benchmark::State& state)
{
  for (auto _ : state) {
    benchmark::DoNotOptimize(syscall(SYS_getppid));
  }
}
BENCHMARK(system_call);

// The first write to a page the kernel has promised and not yet delivered.
void page_fault(benchmark::State& state)
{
  constexpr std::size_t page = 4096, pages = 16 * 1024;
  char* memory = nullptr;
  std::size_t next = pages;
  for (auto _ : state) {
    if (next == pages) {
      state.PauseTiming();
      if (memory) munmap(memory, pages * page);
      memory = static_cast<char*>(mmap(nullptr, pages * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
      next = 0;
      state.ResumeTiming();
    }
    memory[next++ * page] = 1;
  }
  munmap(memory, pages * page);
}
BENCHMARK(page_fault);

// Two threads on the same core hand a byte back and forth through two pipes:
// every iteration is two system calls and two switches of the core from one thread to the other.
void context_switch(benchmark::State& state)
{
  int ping[2], pong[2];
  if (pipe(ping) != 0 || pipe(pong) != 0) {
    state.SkipWithError("pipe failed");
    return;
  }
  std::thread echo{[&] {
    char byte;
    while (read(ping[0], &byte, 1) == 1 && byte != 'q') {
      if (write(pong[1], &byte, 1) != 1) break;
    }
  }};
  char byte = 'x';
  for (auto _ : state) {
    if (write(ping[1], &byte, 1) != 1 || read(pong[0], &byte, 1) != 1) state.SkipWithError("pipe failed");
  }
  byte = 'q';
  if (write(ping[1], &byte, 1) != 1) state.SkipWithError("pipe failed");
  echo.join();
  for (const int fd : {ping[0], ping[1], pong[0], pong[1]}) close(fd);
}
BENCHMARK(context_switch);

void start_and_join_thread(benchmark::State& state)
{
  for (auto _ : state) {
    std::thread t{[] {}};
    t.join();
  }
}
BENCHMARK(start_and_join_thread);
