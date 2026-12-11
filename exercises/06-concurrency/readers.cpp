// Read-mostly data: N threads read a 40-byte configuration, one writer replaces it now and then.
//   taskset -c 6-9 ./readers [updates_per_second]
#include "harness.h"
#include "seqlock.h"
#include "spinlock.h"

#include <cstdlib>
#include <memory>
#include <mutex>
#include <print>
#include <shared_mutex>

namespace {

struct Config {
  double gain, offset, low, high, scale;
};

constexpr std::uint64_t reads = 10'000'000;  // per reader
int updates_per_second = 1000;

template<typename Lock>
struct Locked {
  Lock lock;
  Config value{};
  Config load()
  {
    const std::lock_guard guard(lock);
    return value;
  }
  void store(const Config& c)
  {
    const std::lock_guard guard(lock);
    value = c;
  }
};

struct SharedLocked {
  std::shared_mutex lock;
  Config value{};
  Config load()
  {
    const std::shared_lock guard(lock);
    return value;
  }
  void store(const Config& c)
  {
    const std::lock_guard guard(lock);
    value = c;
  }
};

struct AtomicSharedPtr {
  std::atomic<std::shared_ptr<const Config>> current = std::make_shared<const Config>();
  Config load() { return *current.load(); }
  void store(const Config& c) { current.store(std::make_shared<const Config>(c)); }
};

// Readers load a pointer; the writer publishes a new object and keeps every old one until the end.
// "Never free" is the simplest memory reclamation scheme, and RCU is the way to free them safely.
struct PublishedPointer {
  std::vector<std::unique_ptr<const Config>> versions;
  std::atomic<const Config*> current;
  PublishedPointer() : current(versions.emplace_back(std::make_unique<const Config>()).get()) {}
  Config load() { return *current.load(std::memory_order_acquire); }
  void store(const Config& c)
  {
    current.store(versions.emplace_back(std::make_unique<const Config>(c)).get(), std::memory_order_release);
  }
};

template<typename Shared>
double ns_per_read(int readers)
{
  Shared shared;
  std::atomic<int> running = readers;
  alignas(64) std::atomic<double> sink = 0;
  const auto time = bench::run_threads(readers + 1, [&](int t) {
    if (t == readers) {  // the writer
      const auto gap = std::chrono::nanoseconds(1'000'000'000 / updates_per_second);
      auto next = std::chrono::steady_clock::now() + gap;
      for (double i = 1; running.load(std::memory_order_relaxed) != 0; i += 1) {
        while (std::chrono::steady_clock::now() < next) _mm_pause();
        next += gap;
        shared.store({i, i, i, i, i});
      }
      return;
    }
    double sum = 0;
    for (std::uint64_t i = 0; i < reads; ++i) {
      const Config c = shared.load();
      sum += c.gain - c.scale;  // a torn value would show here
    }
    sink += sum;
    --running;
  });
  if (sink.load() != 0) std::println("TORN READ");
  return time.count() / reads * 1e9;
}

template<typename Shared>
void row(const char* name, int max_readers)
{
  std::print("{:>26}", name);
  for (int readers = 1; readers <= max_readers; ++readers)
    std::print(" | {:8.1f}", bench::best_of(5, [&] { return ns_per_read<Shared>(readers); }));
  std::println("");
}

}  // namespace

int main(int argc, char** argv)
{
  if (argc > 1) updates_per_second = std::atoi(argv[1]);
  const int max_readers = static_cast<int>(bench::allowed_cpus().size()) - 1;
  std::println("ns per read, with one writer making {} updates per second", updates_per_second);
  std::print("{:>26}", "readers");
  for (int readers = 1; readers <= max_readers; ++readers) std::print(" | {:8}", readers);
  std::println("");
  row<Locked<std::mutex>>("std::mutex", max_readers);
  row<Locked<SpinlockPause>>("spinlock", max_readers);
  row<SharedLocked>("std::shared_mutex", max_readers);
  row<AtomicSharedPtr>("atomic<shared_ptr>", max_readers);
  row<SeqLock<Config>>("seqlock", max_readers);
  row<PublishedPointer>("atomic pointer", max_readers);
}
