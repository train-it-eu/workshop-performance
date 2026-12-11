// Moving work to compile time: a lookup table, and a decision made once instead of
// once per element.

#include <benchmark/benchmark.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// --- the value of a hexadecimal digit, three ways
constexpr std::uint8_t hex_digit(char c)
{
  if (c >= '0' && c <= '9') return static_cast<std::uint8_t>(c - '0');
  if (c >= 'a' && c <= 'f') return static_cast<std::uint8_t>(c - 'a' + 10);
  if (c >= 'A' && c <= 'F') return static_cast<std::uint8_t>(c - 'A' + 10);
  return 0;
}

constexpr std::array<std::uint8_t, 256> make_hex_table()
{
  std::array<std::uint8_t, 256> table{};
  for (std::size_t i = 0; i < table.size(); ++i) table[i] = hex_digit(static_cast<char>(i));
  return table;
}

// 1. computed for every character: three ranges to test
[[gnu::noinline]] std::uint64_t hex_sum_computed(std::string_view text)
{
  std::uint64_t sum = 0;
  for (const char c : text) sum += hex_digit(c);
  return sum;
}

// 2. a table built on first use: every lookup asks whether it exists yet
inline std::uint8_t hex_lookup_lazy(char c)
{
  static const std::array<std::uint8_t, 256> table = [] {
    auto t = make_hex_table();
    benchmark::DoNotOptimize(t.data());  // stands for anything that is not constexpr
    return t;
  }();
  return table[static_cast<unsigned char>(c)];
}

[[gnu::noinline]] std::uint64_t hex_sum_lazy_table(std::string_view text)
{
  std::uint64_t sum = 0;
  for (const char c : text) sum += hex_lookup_lazy(c);
  return sum;
}

// 3. a table built by the compiler: 256 bytes of read-only data in the binary
constexpr std::array<std::uint8_t, 256> hex_table = make_hex_table();

static_assert(hex_table['f'] == 15 && hex_table['F'] == 15 && hex_table['7'] == 7);

[[gnu::noinline]] std::uint64_t hex_sum_constexpr_table(std::string_view text)
{
  std::uint64_t sum = 0;
  for (const char c : text) sum += hex_table[static_cast<unsigned char>(c)];
  return sum;
}

// --- when it does not matter: CRC-8 (polynomial 0x07), bit by bit and from a table
constexpr std::uint8_t crc8_step(std::uint8_t crc)
{
  for (int bit = 0; bit < 8; ++bit)
    crc = static_cast<std::uint8_t>(crc & 0x80 ? (crc << 1) ^ 0x07 : crc << 1);
  return crc;
}

[[gnu::noinline]] std::uint8_t crc8_bitwise(std::span<const std::uint8_t> frame)
{
  std::uint8_t crc = 0;
  for (const std::uint8_t byte : frame) crc = crc8_step(crc ^ byte);
  return crc;
}

constexpr std::array<std::uint8_t, 256> crc8_table = [] {
  std::array<std::uint8_t, 256> table{};
  for (std::size_t i = 0; i < table.size(); ++i) table[i] = crc8_step(static_cast<std::uint8_t>(i));
  return table;
}();

[[gnu::noinline]] std::uint8_t crc8_constexpr_table(std::span<const std::uint8_t> frame)
{
  std::uint8_t crc = 0;
  for (const std::uint8_t byte : frame) crc = crc8_table[crc ^ byte];
  return crc;
}

// --- if consteval: one function, two implementations
[[gnu::noinline]] std::uint32_t sum_bytes_runtime(std::span<const std::uint8_t> bytes)
{
  // stands for an implementation with intrinsics, which cannot run at compile time
  std::uint32_t sum = 0;
  for (const std::uint8_t byte : bytes) sum += byte;
  return sum;
}

constexpr std::uint32_t sum_bytes(std::span<const std::uint8_t> bytes)
{
  if consteval {
    std::uint32_t sum = 0;
    for (const std::uint8_t byte : bytes) sum += byte;
    return sum;
  }
  else {
    return sum_bytes_runtime(bytes);
  }
}

constexpr std::array<std::uint8_t, 4> magic{0x7f, 'E', 'L', 'F'};
constinit std::uint32_t magic_sum = sum_bytes(magic);  // evaluated by the compiler
static_assert(sum_bytes(magic) == 0x7f + 'E' + 'L' + 'F');

// --- a decision per element, or a decision per instantiation
enum class operation { attenuate, amplify };

// runtime: the operation is a value, tested inside the loop
[[gnu::noinline]] void process(std::span<float> samples, operation op)
{
  for (float& sample : samples) {
    if (op == operation::attenuate) sample *= 0.5f;
    else sample *= 2.0f;
  }
}

// runtime: the operation is a function pointer
using sample_function = float (*)(float);
float attenuate(float sample) { return sample * 0.5f; }
float amplify(float sample) { return sample * 2.0f; }

[[gnu::noinline]] void process(std::span<float> samples, sample_function function)
{
  for (float& sample : samples) sample = function(sample);
}

// compile time: the operation is a template argument
template<operation Op>
[[gnu::noinline]] void process(std::span<float> samples)
{
  for (float& sample : samples) {
    if constexpr (Op == operation::attenuate) sample *= 0.5f;
    else sample *= 2.0f;
  }
}

// --- the benchmarks
template<auto Sum>
void hex_text(benchmark::State& state)
{
  constexpr std::string_view digits = "0123456789abcdefABCDEF";
  std::string text(4096, '0');
  std::mt19937 gen{42};
  for (char& c : text) c = digits[gen() % digits.size()];
  for (auto _ : state) {
    benchmark::DoNotOptimize(text.data());
    benchmark::DoNotOptimize(Sum(text));
  }
}
BENCHMARK(hex_text<hex_sum_computed>);
BENCHMARK(hex_text<hex_sum_lazy_table>);
BENCHMARK(hex_text<hex_sum_constexpr_table>);

template<auto Crc>
void frame_crc(benchmark::State& state)
{
  std::vector<std::uint8_t> frame(1024, 7);
  for (auto _ : state) {
    benchmark::DoNotOptimize(frame.data());
    benchmark::DoNotOptimize(Crc(frame));
  }
}
BENCHMARK(frame_crc<crc8_bitwise>);
BENCHMARK(frame_crc<crc8_constexpr_table>);

void process_runtime_value(benchmark::State& state)
{
  std::vector<float> samples(4096, 1.0f);
  auto op = operation::attenuate;
  for (auto _ : state) {
    benchmark::DoNotOptimize(op);
    process(samples, op);
    benchmark::DoNotOptimize(samples.data());
    op = op == operation::attenuate ? operation::amplify : operation::attenuate;
  }
}
BENCHMARK(process_runtime_value);

void process_function_pointer(benchmark::State& state)
{
  std::vector<float> samples(4096, 1.0f);
  sample_function function = attenuate;
  for (auto _ : state) {
    benchmark::DoNotOptimize(function);
    process(samples, function);
    benchmark::DoNotOptimize(samples.data());
    function = function == attenuate ? amplify : attenuate;
  }
}
BENCHMARK(process_function_pointer);

void process_template(benchmark::State& state)
{
  std::vector<float> samples(4096, 1.0f);
  bool attenuating = true;
  for (auto _ : state) {
    if (attenuating) process<operation::attenuate>(samples);
    else process<operation::amplify>(samples);
    benchmark::DoNotOptimize(samples.data());
    attenuating = !attenuating;
  }
}
BENCHMARK(process_template);
