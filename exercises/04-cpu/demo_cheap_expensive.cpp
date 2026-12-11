// Cheap and expensive operations. The numbers on the slides of that section come from this file.

#include <benchmark/benchmark.h>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <format>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr std::size_t count = 4096;

std::vector<std::uint32_t> make_keys()
{
  std::vector<std::uint32_t> keys(count);
  std::mt19937 gen(42);
  for (auto& k : keys) k = gen();
  return keys;
}

// --- division, modulo, and what replaces them --------------------------------------------

// The slot of a key in a table: the divisor is known only at run time.
[[gnu::noinline]] std::uint64_t slots_modulo(const std::vector<std::uint32_t>& keys, std::uint32_t buckets)
{
  std::uint64_t sum = 0;
  for (const auto k : keys) sum += k % buckets;
  return sum;
}

// A power-of-two table: the remainder is the low bits.
[[gnu::noinline]] std::uint64_t slots_mask(const std::vector<std::uint32_t>& keys, std::uint32_t buckets)
{
  std::uint64_t sum = 0;
  for (const auto k : keys) sum += k & (buckets - 1);
  return sum;
}

// The divisor is a constant: the compiler emits a multiplication and a shift, not a division.
[[gnu::noinline]] std::uint64_t slots_modulo_constant(const std::vector<std::uint32_t>& keys)
{
  std::uint64_t sum = 0;
  for (const auto k : keys) sum += k % 1000;
  return sum;
}

void modulo_runtime_divisor(benchmark::State& state)
{
  const auto keys = make_keys();
  std::uint32_t buckets = 1000;
  for (auto _ : state) {
    benchmark::DoNotOptimize(buckets);
    auto sum = slots_modulo(keys, buckets);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(modulo_runtime_divisor);

void modulo_constant_divisor(benchmark::State& state)
{
  const auto keys = make_keys();
  for (auto _ : state) {
    auto sum = slots_modulo_constant(keys);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(modulo_constant_divisor);

void modulo_power_of_two_mask(benchmark::State& state)
{
  const auto keys = make_keys();
  std::uint32_t buckets = 1024;
  for (auto _ : state) {
    benchmark::DoNotOptimize(buckets);
    auto sum = slots_mask(keys, buckets);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(modulo_power_of_two_mask);

// A division on the critical path: each result feeds the next one.
[[gnu::noinline]] std::uint64_t chained_division(std::uint64_t value, std::uint64_t divisor, std::size_t n)
{
  for (std::size_t i = 0; i < n; ++i) value = value / divisor + 0xffff'ffff'ffffu;
  return value;
}

[[gnu::noinline]] std::uint64_t chained_modulo(std::uint64_t value, std::uint64_t divisor, std::size_t n)
{
  for (std::size_t i = 0; i < n; ++i) value = value % divisor + 0xffff'ffff'ffffu;
  return value;
}

[[gnu::noinline]] std::uint64_t chained_shift(std::uint64_t value, unsigned shift, std::size_t n)
{
  for (std::size_t i = 0; i < n; ++i) value = (value >> shift) + 0xffff'ffff'ffffu;
  return value;
}

void division_latency(benchmark::State& state)
{
  std::uint64_t divisor = 3;
  for (auto _ : state) {
    benchmark::DoNotOptimize(divisor);
    auto v = chained_division(~0ull, divisor, count);
    benchmark::DoNotOptimize(v);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(division_latency);

void modulo_latency(benchmark::State& state)
{
  std::uint64_t divisor = 0xffff'ffffu;
  for (auto _ : state) {
    benchmark::DoNotOptimize(divisor);
    auto v = chained_modulo(~0ull, divisor, count);
    benchmark::DoNotOptimize(v);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(modulo_latency);

void shift_latency(benchmark::State& state)
{
  unsigned shift = 1;
  for (auto _ : state) {
    benchmark::DoNotOptimize(shift);
    auto v = chained_shift(~0ull, shift, count);
    benchmark::DoNotOptimize(v);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(shift_latency);

// --- float and double --------------------------------------------------------------------

template<typename T>
[[gnu::noinline]] void scale(const std::vector<T>& in, std::vector<T>& out, T gain)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = in[i] * gain;
}

template<typename T>
[[gnu::noinline]] void normalize(const std::vector<T>& in, std::vector<T>& out, T divisor)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = std::sqrt(in[i]) / divisor;
}

template<typename T, auto Operation>
void floating_point(benchmark::State& state)
{
  std::vector<T> in(count), out(count);
  std::mt19937 gen(42);
  std::uniform_real_distribution<T> dist(T(1), T(100));
  for (auto& x : in) x = dist(gen);
  T parameter = T(1.5);
  for (auto _ : state) {
    benchmark::DoNotOptimize(parameter);
    Operation(in, out, parameter);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(floating_point<float, scale<float>>);
BENCHMARK(floating_point<double, scale<double>>);
BENCHMARK(floating_point<float, normalize<float>>);
BENCHMARK(floating_point<double, normalize<double>>);

// A float that silently becomes a double and back: the literal is a double.
[[gnu::noinline]] void attenuate_mixed(const std::vector<float>& in, std::vector<float>& out)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = in[i] * 0.1;
}

[[gnu::noinline]] void attenuate_float(const std::vector<float>& in, std::vector<float>& out)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = in[i] * 0.1f;
}

template<auto Attenuate>
void conversion(benchmark::State& state)
{
  std::vector<float> in(count, 1.5f), out(count);
  for (auto _ : state) {
    Attenuate(in, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(conversion<attenuate_mixed>);
BENCHMARK(conversion<attenuate_float>);

// --- std::pow ----------------------------------------------------------------------------

[[gnu::noinline]] double energy_pow(const std::vector<double>& samples, double exponent)
{
  double sum = 0;
  for (const double s : samples) sum += std::pow(s, exponent);
  return sum;
}

[[gnu::noinline]] double energy_multiply(const std::vector<double>& samples)
{
  double sum = 0;
  for (const double s : samples) sum += s * s;
  return sum;
}

[[gnu::noinline]] double cube_pow(const std::vector<double>& samples)
{
  double sum = 0;
  for (const double s : samples) sum += std::pow(s, 3.0);
  return sum;
}

[[gnu::noinline]] double cube_multiply(const std::vector<double>& samples)
{
  double sum = 0;
  for (const double s : samples) sum += s * s * s;
  return sum;
}

template<auto Cube>
void cube(benchmark::State& state)
{
  std::vector<double> samples(count, 1.5);
  for (auto _ : state) {
    auto e = Cube(samples);
    benchmark::DoNotOptimize(e);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(cube<cube_pow>);
BENCHMARK(cube<cube_multiply>);

void square_with_pow(benchmark::State& state)
{
  std::vector<double> samples(count, 1.5);
  double exponent = 2.0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(exponent);
    auto e = energy_pow(samples, exponent);
    benchmark::DoNotOptimize(e);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(square_with_pow);

void square_with_multiply(benchmark::State& state)
{
  std::vector<double> samples(count, 1.5);
  for (auto _ : state) {
    auto e = energy_multiply(samples);
    benchmark::DoNotOptimize(e);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(square_with_multiply);

// --- text to a number --------------------------------------------------------------------

std::vector<std::string> make_numbers()
{
  std::vector<std::string> numbers(count);
  std::mt19937 gen(42);
  std::uniform_int_distribution<int> dist(0, 9'999'999);
  for (auto& n : numbers) n = std::to_string(dist(gen));
  return numbers;
}

void parse_istringstream(benchmark::State& state)
{
  const auto numbers = make_numbers();
  for (auto _ : state) {
    long sum = 0;
    for (const auto& text : numbers) {
      std::istringstream stream(text);
      int value = 0;
      stream >> value;
      sum += value;
    }
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(parse_istringstream);

void parse_stoi(benchmark::State& state)
{
  const auto numbers = make_numbers();
  for (auto _ : state) {
    long sum = 0;
    for (const auto& text : numbers) sum += std::stoi(text);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(parse_stoi);

void parse_from_chars(benchmark::State& state)
{
  const auto numbers = make_numbers();
  for (auto _ : state) {
    long sum = 0;
    for (const auto& text : numbers) {
      int value = 0;
      std::from_chars(text.data(), text.data() + text.size(), value);
      sum += value;
    }
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(parse_from_chars);

// --- a number to text --------------------------------------------------------------------

struct reading {
  int channel;
  double value;
};

std::vector<reading> make_readings()
{
  std::vector<reading> readings(count);
  std::mt19937 gen(42);
  std::uniform_real_distribution<double> dist(-50.0, 150.0);
  for (std::size_t i = 0; i < count; ++i) readings[i] = {static_cast<int>(i % 64), dist(gen)};
  return readings;
}

void format_ostringstream(benchmark::State& state)
{
  const auto readings = make_readings();
  for (auto _ : state) {
    std::size_t bytes = 0;
    for (const auto& r : readings) {
      std::ostringstream stream;
      stream << r.channel << '=' << r.value << '\n';
      bytes += stream.str().size();
    }
    benchmark::DoNotOptimize(bytes);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(format_ostringstream);

void format_snprintf(benchmark::State& state)
{
  const auto readings = make_readings();
  char buffer[64];
  for (auto _ : state) {
    std::size_t bytes = 0;
    for (const auto& r : readings)
      bytes += static_cast<std::size_t>(std::snprintf(buffer, sizeof(buffer), "%d=%g\n", r.channel, r.value));
    benchmark::DoNotOptimize(bytes);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(format_snprintf);

void format_std_format(benchmark::State& state)
{
  const auto readings = make_readings();
  for (auto _ : state) {
    std::size_t bytes = 0;
    for (const auto& r : readings) bytes += std::format("{}={}\n", r.channel, r.value).size();
    benchmark::DoNotOptimize(bytes);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(format_std_format);

void format_std_format_to(benchmark::State& state)
{
  const auto readings = make_readings();
  char buffer[64];
  for (auto _ : state) {
    std::size_t bytes = 0;
    for (const auto& r : readings)
      bytes += static_cast<std::size_t>(std::format_to_n(buffer, sizeof(buffer), "{}={}\n", r.channel, r.value).size);
    benchmark::DoNotOptimize(bytes);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(format_std_format_to);

void format_to_chars(benchmark::State& state)
{
  const auto readings = make_readings();
  char buffer[64];
  for (auto _ : state) {
    std::size_t bytes = 0;
    for (const auto& r : readings) {
      char* p = std::to_chars(buffer, buffer + sizeof(buffer), r.channel).ptr;
      *p++ = '=';
      p = std::to_chars(p, buffer + sizeof(buffer), r.value).ptr;
      *p++ = '\n';
      bytes += static_cast<std::size_t>(p - buffer);
    }
    benchmark::DoNotOptimize(bytes);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(format_to_chars);

}  // namespace
