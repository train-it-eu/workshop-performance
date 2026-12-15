// One producer, several consumers, and one consumer that cannot keep up.
//   taskset -c 2-5 ./broadcast
#include "broadcast_ring.h"
#include "harness.h"

#include <print>

namespace {

struct Tick {
  std::uint64_t sequence;
  double price, volume;
};

constexpr std::uint64_t messages = 20'000'000;

struct Outcome {
  double million_per_second;
  std::uint64_t received_fast, overruns_slow;
};

Outcome run(int fast_consumers, bool slow_consumer)
{
  BroadcastRing<Tick> ring(4096);
  std::atomic<bool> done = false;
  std::atomic<std::uint64_t> received = 0, overruns = 0;
  double seconds = 0;
  const int consumers = fast_consumers + (slow_consumer ? 1 : 0);
  bench::run_threads(consumers + 1, [&](int t) {
    if (t == 0) {
      const auto start = std::chrono::steady_clock::now();
      for (std::uint64_t i = 0; i < messages; ++i) ring.publish({i, 100.0, 1.0});
      seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
      done.store(true, std::memory_order_release);
      return;
    }
    const bool slow = slow_consumer && t == consumers;
    std::uint64_t cursor = 0, count = 0, lapped = 0, x = 1;
    Tick tick;
    while (!done.load(std::memory_order_acquire)) switch (ring.read(cursor, tick)) {
        case BroadcastRing<Tick>::Read::ok:
          ++count;
          if (slow)
            for (int i = 0; i < 100; ++i) x = bench::xorshift(x);
          break;
        case BroadcastRing<Tick>::Read::overrun:
          ++lapped;
          cursor += 2048;  // give up on what was lost, rejoin half a lap ahead
          break;
        case BroadcastRing<Tick>::Read::nothing_new: break;
      }
    if (slow)
      overruns += lapped + (x == 0);
    else
      received += count;
  });
  return {messages / seconds / 1e6, fast_consumers ? received / static_cast<std::uint64_t>(fast_consumers) : 0,
          overruns.load()};
}

}  // namespace

int main()
{
  std::println("{:>24} | {:>12} | {:>18} | {:>14}", "consumers", "producer M/s", "a fast one received", "slow: overruns");
  const auto row = [](const char* name, int fast, bool slow) {
    Outcome best = run(fast, slow);
    for (int i = 0; i < 4; ++i)
      if (const Outcome o = run(fast, slow); o.million_per_second > best.million_per_second) best = o;
    std::println("{:>24} | {:12.1f} | {:17.1f}% | {:14}", name, best.million_per_second,
                 100.0 * static_cast<double>(best.received_fast) / messages, best.overruns_slow);
  };
  row("none", 0, false);
  row("1 fast", 1, false);
  row("2 fast", 2, false);
  row("3 fast", 3, false);
  row("2 fast + 1 slow", 2, true);
}
