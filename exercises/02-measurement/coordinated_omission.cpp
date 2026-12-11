// Coordinated omission: the same run, measured the way a closed-loop load generator does it,
// and from the time each request was meant to be sent.
//
// The load: one request every 100 us. The service: 20 us of work per request, and every
// 4000th request a stall of 10 ms (a page fault storm, a log flush, a pause of the runtime).
// The generator waits for each reply before it sends the next request, as most simple
// load generators and most hand-written test loops do.
//
//   taskset -c 2 ./coordinated_omission

#include "latency_report.h"
#include <chrono>
#include <cstddef>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using clock_type = std::chrono::steady_clock;

constexpr std::size_t requests = 20'000;
constexpr auto period = 100us;   // the schedule: 10 000 requests per second
constexpr auto work = 20us;      // what one request costs the service
constexpr std::size_t stall_every = 4'000;
constexpr auto stall = 10ms;

void serve(std::size_t request)
{
  if (request % stall_every == stall_every - 1) std::this_thread::sleep_for(stall);
  const auto until = clock_type::now() + work;
  while (clock_type::now() < until) {}  // busy: the service computes
}

int main()
{
  std::vector<latency> from_actual_send, from_intended_send;
  from_actual_send.reserve(requests);
  from_intended_send.reserve(requests);

  const auto start = clock_type::now();
  for (std::size_t i = 0; i < requests; ++i) {
    const auto intended = start + i * period;
    while (clock_type::now() < intended) {}  // wait for the schedule, never ahead of it
    const auto sent = clock_type::now();     // later than intended after a stall
    serve(i);
    const auto replied = clock_type::now();
    from_actual_send.push_back(replied - sent);
    from_intended_send.push_back(replied - intended);
  }

  print_summary("from send", from_actual_send);
  print_summary("from schedule", from_intended_send);
}
