// What does a cold hot path cost?
//
// A handler that is fast when it runs back to back: it looks an id up in a table and updates
// one entry. Between two real messages a real system does other work, which takes the
// handler's data out of the caches and its branches out of the predictor.
//
//   hot:     the handler is called twice back to back, the second call timed
//   cold:    other work runs between two calls
//   warmed:  other work runs, then the handler processes a dummy message, then the real one
//
//   warm_up [messages]

#include "tsc_clock.h"
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <print>
#include <random>
#include <vector>

namespace {

struct Entry {
  std::uint64_t key = 0;
  double limit = 0.0;
  std::uint64_t hits = 0;
  double total = 0.0;
};

class Handler {
public:
  Handler() : entries_(size)
  {
    for (std::size_t id = 0; id < size; ++id) {
      const std::uint64_t key = (id + 1) * 2654435761u;   // never 0: 0 marks an empty slot
      std::size_t slot = key & (size - 1);
      while (entries_[slot].key != 0) slot = (slot + 1) & (size - 1);
      entries_[slot] = {key, 100.0 + static_cast<double>(id % 50), 0, 0};
    }
  }

  // Finds the entry of the id by open addressing and updates it.
  [[gnu::noinline]] double on_message(std::uint64_t id, double value, bool dummy = false)
  {
    const std::uint64_t key = (id + 1) * 2654435761u;
    std::size_t slot = key & (size - 1);
    while (entries_[slot].key != key) slot = (slot + 1) & (size - 1);
    Entry& entry = entries_[slot];
    if (value > entry.limit) value = entry.limit;
    if (dummy) return value;   // everything but the write
    ++entry.hits;
    entry.total += value;
    return entry.total;
  }

private:
  static constexpr std::size_t size = 1 << 12;   // 4096 entries of 32 bytes: 128 KiB
  std::vector<Entry> entries_;
};

// The rest of the application: walks 64 MiB, enough to evict everything the handler uses.
[[gnu::noinline]] std::uint64_t other_work(std::vector<std::uint64_t>& memory)
{
  std::uint64_t sum = 0;
  for (std::size_t i = 0; i < memory.size(); i += 8) sum += memory[i]++;
  return sum;
}

void report(const char* name, std::vector<double>& ns)
{
  std::ranges::sort(ns);
  std::println("{:<8} min {:7.1f} ns  p50 {:7.1f} ns  p90 {:7.1f} ns", name, ns.front(), ns[ns.size() / 2],
               ns[ns.size() * 9 / 10]);
}

}  // namespace

int main(int argc, char* argv[])
{
  const std::size_t messages = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 300;
  const double ns_per_tick = nanoseconds_per_tick();
  Handler handler;
  std::vector<std::uint64_t> memory(8 << 20, 1);
  std::mt19937_64 rng(7);
  std::uniform_int_distribution<std::uint64_t> any_id(0, 4095);
  std::uint64_t sink = 0;

  std::vector<double> hot, cold, warmed;
  for (std::size_t i = 0; i < messages; ++i) {
    const std::uint64_t id = any_id(rng);
    const double value = 90.0 + static_cast<double>(i % 30);

    // One call before the timed one, as the warmed case has its dummy: then the two differ only by
    // the other work. A run of 16 or more calls made the timed call 26 or 125 ns at p50, depending
    // only on the alignment of the code (2026-12-14: -fno-omit-frame-pointer or -falign-loops
    // flipped it).
    sink += static_cast<std::uint64_t>(handler.on_message(id, value));
    std::uint64_t start = ticks_fenced();
    sink += static_cast<std::uint64_t>(handler.on_message(id, value));
    hot.push_back(static_cast<double>(ticks_fenced() - start) * ns_per_tick);

    sink += other_work(memory);
    const std::uint64_t cold_id = any_id(rng);
    start = ticks_fenced();
    sink += static_cast<std::uint64_t>(handler.on_message(cold_id, value));
    cold.push_back(static_cast<double>(ticks_fenced() - start) * ns_per_tick);

    sink += other_work(memory);
    const std::uint64_t next_id = any_id(rng);
    sink += static_cast<std::uint64_t>(handler.on_message(next_id, value, true));   // the dummy message
    start = ticks_fenced();
    sink += static_cast<std::uint64_t>(handler.on_message(next_id, value));
    warmed.push_back(static_cast<double>(ticks_fenced() - start) * ns_per_tick);
  }
  report("hot", hot);
  report("cold", cold);
  report("warmed", warmed);
  std::println("(checksum {})", sink % 1000);
}
