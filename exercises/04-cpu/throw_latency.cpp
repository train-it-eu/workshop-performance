// The latency of every single call, not the average: the same decoder as in error_reporting.cpp,
// with 0.1% of the fields malformed, reported by an exception and by std::expected.
//
// The median is dominated by the two clock reads around each call, so read the SHAPE of the
// distribution here, and the throughput in error_reporting_solution.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <print>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

constexpr int layers = 10;

struct malformed_field : std::runtime_error {
  explicit malformed_field(int field) : std::runtime_error("malformed field"), field(field) {}
  int field;
};

namespace throwing {

[[gnu::noinline]] int decode_field(int raw, bool malformed)
{
  if (malformed) throw malformed_field{raw};
  return raw * 2;
}

template<int Layer>
[[gnu::noinline]] int decode_layer(int raw, bool malformed)
{
  if constexpr (Layer == 0)
    return decode_field(raw, malformed);
  else
    return decode_layer<Layer - 1>(raw, malformed) + 1;
}

[[gnu::noinline]] int decode(int raw, bool malformed)
{
  try {
    return decode_layer<layers>(raw, malformed);
  }
  catch (const malformed_field& error) {
    return -error.field;
  }
}

}  // namespace throwing

namespace returning {

struct decode_error {
  int field;
};

[[gnu::noinline]] std::expected<int, decode_error> decode_field(int raw, bool malformed)
{
  if (malformed) return std::unexpected(decode_error{raw});
  return raw * 2;
}

template<int Layer>
[[gnu::noinline]] std::expected<int, decode_error> decode_layer(int raw, bool malformed)
{
  if constexpr (Layer == 0) {
    return decode_field(raw, malformed);
  }
  else {
    auto value = decode_layer<Layer - 1>(raw, malformed);
    if (!value) return value;
    return *value + 1;
  }
}

[[gnu::noinline]] int decode(int raw, bool malformed)
{
  const auto value = decode_layer<layers>(raw, malformed);
  return value ? *value : -value.error().field;
}

}  // namespace returning

template<typename Decode>
std::vector<double> measure(Decode decode, const std::vector<char>& malformed)
{
  std::vector<double> latency(malformed.size());
  long long checksum = 0;
  for (std::size_t i = 0; i < malformed.size(); ++i) {
    const auto start = std::chrono::steady_clock::now();
    checksum += decode(static_cast<int>(i & 0xff), malformed[i]);
    const auto stop = std::chrono::steady_clock::now();
    latency[i] = std::chrono::duration<double, std::nano>(stop - start).count();
  }
  volatile long long sink = checksum;
  (void)sink;
  std::ranges::sort(latency);
  return latency;
}

void report(const char* label, const std::vector<double>& sorted)
{
  const auto at = [&](double q) { return sorted[static_cast<std::size_t>(q * static_cast<double>(sorted.size() - 1))]; };
  std::println("{:<12} {:>8.0f} {:>8.0f} {:>8.0f} {:>8.0f} {:>8.0f} {:>10.0f}", label, at(0.50), at(0.90),
               at(0.99), at(0.999), at(0.9999), sorted.back());
}

}  // namespace

int main()
{
  constexpr std::size_t calls = 2'000'000;
  constexpr double failure_rate = 0.001;

  std::vector<char> malformed(calls);
  std::mt19937 gen(42);
  std::bernoulli_distribution dist(failure_rate);
  for (auto& m : malformed) m = dist(gen);

  measure(throwing::decode, malformed);  // warm-up: the first throw loads and caches the unwind tables
  measure(returning::decode, malformed);

  std::println("latency of one call in ns, {} calls, {}% malformed", calls, failure_rate * 100);
  std::println("{:<12} {:>8} {:>8} {:>8} {:>8} {:>8} {:>10}", "", "p50", "p90", "p99", "p99.9", "p99.99", "max");
  report("exceptions", measure(throwing::decode, malformed));
  report("expected", measure(returning::decode, malformed));
}
