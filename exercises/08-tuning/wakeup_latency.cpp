// How long does it take a waiting thread to notice that there is work?
//
// A producer publishes a time stamp; a consumer on another core waits for it and measures how
// late it sees it. The consumer waits in one of two ways:
//
//   sleep:  blocked in the kernel (std::atomic::wait, a futex), woken by the producer
//   spin:   polling the variable in a loop, never leaving the CPU
//
//   wakeup_latency [producer core] [consumer core] [messages]

#include "capstone/affinity.h"
#include "tsc_clock.h"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <print>
#include <thread>
#include <vector>
#include <immintrin.h>

namespace {

void report(const char* name, std::vector<double>& ns)
{
  std::ranges::sort(ns);
  const auto at = [&](double p) { return ns[static_cast<std::size_t>(p / 100.0 * static_cast<double>(ns.size() - 1))]; };
  std::println("{:<6} min {:9.0f} ns  p50 {:9.0f} ns  p99 {:9.0f} ns  max {:9.0f} ns", name, ns.front(), at(50),
               at(99), ns.back());
}

std::vector<double> run(bool spin, int producer_core, int consumer_core, std::size_t messages, double ns_per_tick)
{
  alignas(64) std::atomic<std::uint64_t> published = 0;   // the producer's time stamp, 0: nothing yet
  alignas(64) std::atomic<bool> consumed = true;
  std::vector<double> latency;
  latency.reserve(messages);

  std::jthread consumer([&] {
    pin_this_thread(consumer_core);
    for (std::size_t i = 0; i < messages; ++i) {
      std::uint64_t sent = 0;
      if (spin) {
        while ((sent = published.load(std::memory_order_acquire)) == 0) _mm_pause();
      }
      else {
        published.wait(0, std::memory_order_acquire);
        sent = published.load(std::memory_order_acquire);
      }
      // Signed: two cores of a virtual machine do not have to agree on the counter.
      latency.push_back(static_cast<double>(static_cast<std::int64_t>(ticks() - sent)) * ns_per_tick);
      published.store(0, std::memory_order_release);
      consumed.store(true, std::memory_order_release);
    }
  });

  pin_this_thread(producer_core);
  for (std::size_t i = 0; i < messages; ++i) {
    while (!consumed.load(std::memory_order_acquire)) _mm_pause();
    consumed.store(false, std::memory_order_release);
    // A message every 2 ms: long enough for a sleeping consumer to be really asleep.
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    published.store(ticks(), std::memory_order_release);
    if (!spin) published.notify_one();
  }
  consumer.join();
  return latency;
}

}  // namespace

int main(int argc, char* argv[])
{
  const int producer_core = argc > 1 ? std::atoi(argv[1]) : -1;
  const int consumer_core = argc > 2 ? std::atoi(argv[2]) : -1;
  const std::size_t messages = argc > 3 ? std::strtoull(argv[3], nullptr, 10) : 2000;
  const double ns_per_tick = nanoseconds_per_tick();

  auto sleeping = run(false, producer_core, consumer_core, messages, ns_per_tick);
  auto spinning = run(true, producer_core, consumer_core, messages, ns_per_tick);
  report("sleep", sleeping);
  report("spin", spinning);
}
