// Exercise: The cost of reporting a failure
//
// A telemetry decoder reads a value through ten nested layers of framing. The innermost
// layer can find the field malformed, and reports it with an exception that only the
// caller of decode() handles.
//
// Measure what one call costs when 0%, 0.01%, 1% and 50% of the fields are malformed.
// Then report the failure without throwing, measure again, and find the failure rate at
// which the two cost the same.

#include <benchmark/benchmark.h>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

constexpr int layers = 10;

struct malformed_field : std::runtime_error {
  explicit malformed_field(int field) : std::runtime_error("malformed field"), field(field) {}
  int field;
};

// --- the decoder ------------------------------------------------------------------------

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

// Returns the decoded value, or the negated field number when the field was malformed.
[[gnu::noinline]] int decode(int raw, bool malformed)
{
  try {
    return decode_layer<layers>(raw, malformed);
  }
  catch (const malformed_field& error) {
    return -error.field;
  }
}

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

void with_exceptions(benchmark::State& state)
{
  const auto malformed = make_input(state.range(0));
  std::size_t i = 0;
  for (auto _ : state) {
    auto value = decode(static_cast<int>(i & 0xff), malformed[i & 0xffff]);
    benchmark::DoNotOptimize(value);
    ++i;
  }
}
// malformed fields per million: 0%, 0.01%, 1%, 50%
BENCHMARK(with_exceptions)->Arg(0)->Arg(100)->Arg(10'000)->Arg(500'000);

}  // namespace
