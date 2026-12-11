// Exercise: What does the average hide?
// Solution

#include "gateway.h"
#include "latency_report.h"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <print>
#include <string>
#include <string_view>
#include <vector>

// Before: the reading arrives as text, becomes a number, and becomes text again.
std::string make_reply_before(std::string_view request, const limits& range)
{
  double reading = 0.0;
  std::from_chars(request.data(), request.data() + request.size(), reading);
  if (reading < range.low) return "LOW";
  if (reading > range.high) return "HIGH";
  return std::format("{:.3f}", reading);
}

// After: the interface changed, not the formatting. The text of the reading is already
// in the request, so the reply refers to it.
std::string_view make_reply(std::string_view request, const limits& range)
{
  double reading = 0.0;
  std::from_chars(request.data(), request.data() + request.size(), reading);
  if (reading < range.low) return "LOW";
  if (reading > range.high) return "HIGH";
  return request;
}

struct timing {
  std::chrono::steady_clock::time_point received;
  std::chrono::steady_clock::time_point replied;
};

template<typename MakeReply>
void run(std::string_view title, const std::vector<std::string>& requests, const limits& range, MakeReply make_reply)
{
  std::vector<timing> timings;
  timings.reserve(requests.size());
  std::size_t bytes_sent = 0;

  for (const std::string& request : requests) {
    const auto received = std::chrono::steady_clock::now();
    const auto reply = make_reply(request, range);
    const auto replied = std::chrono::steady_clock::now();
    bytes_sent += reply.size();
    timings.push_back({received, replied});
  }

  // Slice the samples by what the request was: the input explains the shape.
  std::vector<latency> all, out_of_range, in_range;
  for (std::size_t i = 0; i < requests.size(); ++i) {
    const latency sample = timings[i].replied - timings[i].received;
    const double reading = std::stod(requests[i]);
    all.push_back(sample);
    (reading < range.low || reading > range.high ? out_of_range : in_range).push_back(sample);
  }

  std::println("--- {} ({} bytes sent)", title, bytes_sent);
  print_histogram("all requests", all, latency{10}, latency{200});
  print_summary("all requests", all);
  print_summary("LOW or HIGH", out_of_range);
  print_summary("in range", in_range);
  std::println("");

  if (FILE* file = std::fopen(std::format("replies_{}.csv", title).c_str(), "w")) {
    std::println(file, "reply_ns,kind");
    for (std::size_t i = 0; i < requests.size(); ++i) {
      const double reading = std::stod(requests[i]);
      std::println(file, "{},{}", (timings[i].replied - timings[i].received).count(),
                   reading < range.low || reading > range.high ? "LOW or HIGH" : "in range");
    }
    std::fclose(file);
  }
}

int main()
{
  const limits range{.low = 17.3, .high = 22.7};
  const auto requests = generate_requests(1'000'000);
  run("before", requests, range, make_reply_before);
  run("after", requests, range, make_reply);
}
