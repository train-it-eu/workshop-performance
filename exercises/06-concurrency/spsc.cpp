// One producer, one consumer: throughput, and the latency of a single message.
//   taskset -c 2-5 ./spsc
#include "harness.h"
#include "mutex_queue.h"
#include "spsc_ring.h"

#include <print>

namespace {

constexpr std::size_t capacity = 4096;

// As fast as both sides can go.
template<typename Queue>
double throughput()
{
  constexpr std::uint64_t messages = 4'000'000;
  Queue queue(capacity);
  std::uint64_t sum = 0;
  const auto time = bench::run_threads(2, [&](int t) {
    if (t == 0)
      for (std::uint64_t i = 0; i < messages; ++i)
        while (!queue.try_push(i)) _mm_pause();
    else
      for (std::uint64_t i = 0, value; i < messages; ++i) {
        while (!queue.try_pop(value)) _mm_pause();
        sum += value;
      }
  });
  if (sum != messages * (messages - 1) / 2) std::println("LOST MESSAGES");
  return messages / time.count() / 1e6;
}

struct Latency {
  double p50, p99, p999, max;
};

// One message every `gap_ns`: the queue is nearly always empty, as in a system that keeps up.
// The message carries the time it was sent at; the consumer measures how old it is on arrival.
template<typename Queue, bool Blocking = false>
Latency latency()
{
  constexpr int messages = 100'000;
  constexpr double gap_ns = 5'000;
  Queue queue(capacity);
  std::vector<std::uint64_t> ticks;
  ticks.reserve(messages);
  const auto gap = static_cast<std::uint64_t>(gap_ns * bench::tsc_ticks_per_ns());
  bench::run_threads(2, [&](int t) {
    if (t == 0) {
      auto next = __rdtsc() + gap;
      for (int i = 0; i < messages; ++i) {
        while (__rdtsc() < next) _mm_pause();
        next += gap;
        while (!queue.try_push(__rdtsc())) _mm_pause();
      }
    }
    else
      for (int i = 0; i < messages; ++i) {
        std::uint64_t sent;
        if constexpr (Blocking)
          queue.pop(sent);
        else
          while (!queue.try_pop(sent)) {}
        ticks.push_back(__rdtsc() - sent);
      }
  });
  const auto ns = [&](double q) { return static_cast<double>(bench::quantile(ticks, q)) / bench::tsc_ticks_per_ns(); };
  return {ns(0.5), ns(0.99), ns(0.999), ns(1.0)};
}

template<typename Queue>
void throughput_row(const char* name)
{
  std::println("{:>34} | {:10.1f}", name, -bench::best_of(5, [] { return -throughput<Queue>(); }));
}

void latency_row(const char* name, auto measure)
{
  // the run with the best 99.9th percentile out of five
  Latency best = measure();
  for (int i = 0; i < 4; ++i)
    if (const Latency l = measure(); l.p999 < best.p999) best = l;
  std::println("{:>34} | {:9.0f} | {:9.0f} | {:9.0f} | {:9.0f}", name, best.p50, best.p99, best.p999, best.max);
}

}  // namespace

int main()
{
  using Message = std::uint64_t;
  std::println("{:>34} | {:>10}", "throughput", "million/s");
  throughput_row<MutexQueue<Message>>("std::mutex + std::deque");
  throughput_row<RingIncrement<Message>>("ring: ++ on the indices");
  throughput_row<RingBasic<Message>>("ring: basic");
  throughput_row<RingPadded<Message>>("ring: + own lines, mask");
  throughput_row<RingCached<Message>>("ring: + cached indices");

  std::println("\n{:>34} | {:>9} | {:>9} | {:>9} | {:>9}", "latency of one message, ns", "median", "99%", "99.9%",
               "max");
  latency_row("mutex + condition_variable", [] { return latency<MutexQueue<Message>, true>(); });
  latency_row("mutex, consumer polls", [] { return latency<MutexQueue<Message>>(); });
  latency_row("ring, consumer polls", [] { return latency<RingCached<Message>>(); });
}
