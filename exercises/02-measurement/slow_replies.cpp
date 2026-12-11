// Exercise: What does the average hide?
//
// A gateway receives readings from weather stations as text. It answers every request:
// "LOW" or "HIGH" when the reading is outside of the limits and somebody has to look at
// the station, and the reading itself when all is well.
//
// The gateway records when every request arrived and when its reply was ready, in memory,
// and reports after the run. The report says the average reply is fast enough, and the
// operators of some stations disagree.
//
// Find out how long a request really waits and what decides it. Then make the slow
// replies fast.

#include "gateway.h"
#include "latency_report.h"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <numeric>
#include <print>
#include <string>
#include <string_view>
#include <vector>

std::string make_reply(std::string_view request, const limits& range)
{
  double reading = 0.0;
  std::from_chars(request.data(), request.data() + request.size(), reading);
  if (reading < range.low) return "LOW";
  if (reading > range.high) return "HIGH";
  return std::format("{:.3f}", reading);
}

struct timing {
  std::chrono::steady_clock::time_point received;
  std::chrono::steady_clock::time_point replied;
};

int main()
{
  const limits range{.low = 17.3, .high = 22.7};
  const auto requests = generate_requests(1'000'000);

  std::vector<timing> timings;  // the i-th entry belongs to the i-th request
  timings.reserve(requests.size());
  std::size_t bytes_sent = 0;

  for (const std::string& request : requests) {
    const auto received = std::chrono::steady_clock::now();
    const std::string reply = make_reply(request, range);
    const auto replied = std::chrono::steady_clock::now();
    bytes_sent += reply.size();  // stands in for the network
    timings.push_back({received, replied});
  }

  // --- the report, after the run -----------------------------------------------------
  std::vector<latency> all;
  all.reserve(timings.size());
  for (const timing& t : timings) all.push_back(t.replied - t.received);

  const latency mean = std::reduce(all.begin(), all.end()) / static_cast<long>(all.size());
  std::println("{} requests, {} bytes sent, mean reply time {}", requests.size(), bytes_sent, mean);
}
