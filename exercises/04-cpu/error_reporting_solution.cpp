// Exercise: The cost of reporting a failure
//
// A telemetry decoder reads a value through ten nested layers of framing. The innermost
// layer can find the field malformed, and reports it with an exception that only the
// caller of decode() handles.
//
// Measure what one call costs when 0%, 0.01%, 1% and 50% of the fields are malformed.
// Then report the failure without throwing, measure again, and find the failure rate at
// which the two cost the same.
//
// Solution

#include <benchmark/benchmark.h>
#include <cstdint>
#include <expected>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

constexpr int layers = 10;

struct malformed_field : std::runtime_error {
  explicit malformed_field(int field) : std::runtime_error("malformed field"), field(field) {}
  int field;
};

// --- with an exception ------------------------------------------------------------------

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

// --- with std::expected: every layer checks, and passes the failure on ------------------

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

// --- with an error code and an output parameter -----------------------------------------

namespace error_code {

[[gnu::noinline]] bool decode_field(int raw, bool malformed, int& value)
{
  if (malformed) return false;
  value = raw * 2;
  return true;
}

template<int Layer>
[[gnu::noinline]] bool decode_layer(int raw, bool malformed, int& value)
{
  if constexpr (Layer == 0) {
    return decode_field(raw, malformed, value);
  }
  else {
    if (!decode_layer<Layer - 1>(raw, malformed, value)) return false;
    value += 1;
    return true;
  }
}

[[gnu::noinline]] int decode(int raw, bool malformed)
{
  int value = 0;
  return decode_layer<layers>(raw, malformed, value) ? value : -raw;
}

}  // namespace error_code

// --- the measurement --------------------------------------------------------------------

// Which of the next 65 536 fields are malformed: `per_million` of every million, at random.
std::vector<char> make_input(std::int64_t per_million)
{
  std::vector<char> malformed(1 << 16);
  std::mt19937 gen(42);
  std::bernoulli_distribution dist(static_cast<double>(per_million) / 1e6);
  for (auto& m : malformed) m = dist(gen);
  return malformed;
}

template<auto Decode>
void measure(benchmark::State& state)
{
  const auto malformed = make_input(state.range(0));
  std::size_t i = 0;
  for (auto _ : state) {
    auto value = Decode(static_cast<int>(i & 0xff), malformed[i & 0xffff]);
    benchmark::DoNotOptimize(value);
    ++i;
  }
}

// malformed fields per million: from none to all of them
#define FAILURE_RATES \
  Arg(0)->Arg(10)->Arg(30)->Arg(100)->Arg(300)->Arg(1000)->Arg(10'000)->Arg(100'000)->Arg(500'000)->Arg(1'000'000)

BENCHMARK(measure<throwing::decode>)->Name("with_exceptions")->FAILURE_RATES;
BENCHMARK(measure<returning::decode>)->Name("with_expected")->FAILURE_RATES;
BENCHMARK(measure<error_code::decode>)->Name("with_error_code")->FAILURE_RATES;

}  // namespace
