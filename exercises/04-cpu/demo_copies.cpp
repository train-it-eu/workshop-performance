// Doing less work: each pair of benchmarks does the same job with and without a hidden copy.
// The numbers on the slides of the "Doing less work" section come from this file.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::vector<std::string> make_names(std::size_t count)
{
  std::vector<std::string> names;
  names.reserve(count);
  for (std::size_t i = 0; i < count; ++i)
    names.push_back("plant-7/line-3/temperature-sensor-" + std::to_string(i));
  return names;
}

// --- range-for by value ----------------------------------------------------------------

void range_for_by_value(benchmark::State& state)
{
  const auto names = make_names(1000);
  for (auto _ : state) {
    std::size_t total = 0;
    for (auto name : names) total += name.size();
    benchmark::DoNotOptimize(total);
  }
}
BENCHMARK(range_for_by_value);

void range_for_by_reference(benchmark::State& state)
{
  const auto names = make_names(1000);
  for (auto _ : state) {
    std::size_t total = 0;
    for (const auto& name : names) total += name.size();
    benchmark::DoNotOptimize(total);
  }
}
BENCHMARK(range_for_by_reference);

// --- the element of a map is pair<const K, V> ------------------------------------------

std::map<std::string, double> make_calibration()
{
  std::map<std::string, double> result;
  for (const auto& name : make_names(1000)) result.emplace(name, 1.5);
  return result;
}

// gcc and clang warn about the next loop with -Wall (-Wrange-loop-construct). Silenced here: it is the point.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wrange-loop-construct"
void map_wrong_element_type(benchmark::State& state)
{
  const auto calibration = make_calibration();
  for (auto _ : state) {
    double total = 0;
    for (const std::pair<std::string, double>& entry : calibration) total += entry.second;
    benchmark::DoNotOptimize(total);
  }
}
#pragma GCC diagnostic pop
BENCHMARK(map_wrong_element_type);

void map_auto(benchmark::State& state)
{
  const auto calibration = make_calibration();
  for (auto _ : state) {
    double total = 0;
    for (const auto& entry : calibration) total += entry.second;
    benchmark::DoNotOptimize(total);
  }
}
BENCHMARK(map_auto);

// --- a lookup that builds its key ------------------------------------------------------

template<typename Compare>
std::map<std::string, double, Compare> make_calibration_with()
{
  std::map<std::string, double, Compare> result;
  for (const auto& name : make_names(1000)) result.emplace(name, 1.5);
  return result;
}

void map_find_string_key(benchmark::State& state)
{
  const auto calibration = make_calibration_with<std::less<std::string>>();
  const std::string_view key = "plant-7/line-3/temperature-sensor-500";  // e.g. parsed from a message
  for (auto _ : state) {
    auto it = calibration.find(std::string(key));  // builds a std::string
    benchmark::DoNotOptimize(it);
  }
}
BENCHMARK(map_find_string_key);

void map_find_transparent(benchmark::State& state)
{
  const auto calibration = make_calibration_with<std::less<>>();
  const std::string_view key = "plant-7/line-3/temperature-sensor-500";
  for (auto _ : state) {
    auto it = calibration.find(key);  // compares the view directly
    benchmark::DoNotOptimize(it);
  }
}
BENCHMARK(map_find_transparent);

// --- a temporary built on every call of a lambda ---------------------------------------

void lambda_temporary_per_call(benchmark::State& state)
{
  const auto names = make_names(1000);
  const std::string plant = "plant-7";
  for (auto _ : state) {
    auto count = std::ranges::count_if(
      names, [&](const std::string& name) { return name.starts_with(plant + "/line-3/"); });
    benchmark::DoNotOptimize(count);
  }
}
BENCHMARK(lambda_temporary_per_call);

void lambda_init_capture(benchmark::State& state)
{
  const auto names = make_names(1000);
  const std::string plant = "plant-7";
  for (auto _ : state) {
    auto count = std::ranges::count_if(
      names, [prefix = plant + "/line-3/"](const std::string& name) { return name.starts_with(prefix); });
    benchmark::DoNotOptimize(count);
  }
}
BENCHMARK(lambda_init_capture);

// --- returning by value in a loop, against a buffer that is reused ---------------------

[[gnu::noinline]] std::vector<double> decode(std::span<const std::int16_t> frame)
{
  std::vector<double> samples;
  samples.reserve(frame.size());
  for (const auto raw : frame) samples.push_back(raw * 0.01);
  return samples;
}

[[gnu::noinline]] void decode(std::span<const std::int16_t> frame, std::vector<double>& samples)
{
  samples.clear();
  for (const auto raw : frame) samples.push_back(raw * 0.01);
}

void return_by_value(benchmark::State& state)
{
  const std::vector<std::int16_t> frame(static_cast<std::size_t>(state.range(0)), 1234);
  for (auto _ : state) {
    const auto samples = decode(frame);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(return_by_value)->Arg(64)->Arg(4096);

void reused_out_parameter(benchmark::State& state)
{
  const std::vector<std::int16_t> frame(static_cast<std::size_t>(state.range(0)), 1234);
  std::vector<double> samples;
  for (auto _ : state) {
    decode(frame, samples);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(reused_out_parameter)->Arg(64)->Arg(4096);

// --- a setter: by value and move, against const reference and assign -------------------

class channel_by_value {
  std::string name_;
public:
  [[gnu::noinline]] void rename(std::string name) { name_ = std::move(name); }
};

class channel_by_reference {
  std::string name_;
public:
  [[gnu::noinline]] void rename(const std::string& name) { name_ = name; }
};

template<typename Channel>
void setter_lvalue(benchmark::State& state)
{
  const std::string name = "plant-7/line-3/temperature-sensor-12";
  Channel channel;
  for (auto _ : state) {
    channel.rename(name);
    benchmark::DoNotOptimize(channel);
  }
}
BENCHMARK(setter_lvalue<channel_by_value>);
BENCHMARK(setter_lvalue<channel_by_reference>);

template<typename Channel>
void setter_rvalue(benchmark::State& state)
{
  Channel channel;
  for (auto _ : state) {
    channel.rename(std::string(36, 'x'));
    benchmark::DoNotOptimize(channel);
  }
}
BENCHMARK(setter_rvalue<channel_by_value>);
BENCHMARK(setter_rvalue<channel_by_reference>);

// --- reserve ---------------------------------------------------------------------------

void push_back_no_reserve(benchmark::State& state)
{
  const auto count = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    std::vector<double> samples;
    for (std::size_t i = 0; i < count; ++i) samples.push_back(static_cast<double>(i));
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(push_back_no_reserve)->Arg(1000);

void push_back_reserve(benchmark::State& state)
{
  const auto count = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    std::vector<double> samples;
    samples.reserve(count);
    for (std::size_t i = 0; i < count; ++i) samples.push_back(static_cast<double>(i));
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(push_back_reserve)->Arg(1000);

// --- a vector that grows moves its elements only when the move cannot throw ------------

struct record_throwing_move {
  std::string name;
  explicit record_throwing_move(std::string n) : name(std::move(n)) {}
  record_throwing_move(const record_throwing_move&) = default;
  record_throwing_move(record_throwing_move&& other) : name(std::move(other.name)) {}
};

struct record_noexcept_move {
  std::string name;
  explicit record_noexcept_move(std::string n) : name(std::move(n)) {}
  record_noexcept_move(const record_noexcept_move&) = default;
  record_noexcept_move(record_noexcept_move&& other) noexcept : name(std::move(other.name)) {}
};

template<typename Record>
void vector_growth(benchmark::State& state)
{
  const auto names = make_names(1000);
  for (auto _ : state) {
    std::vector<Record> records;
    for (const auto& name : names) records.emplace_back(name);
    benchmark::DoNotOptimize(records.data());
  }
}
BENCHMARK(vector_growth<record_throwing_move>);
BENCHMARK(vector_growth<record_noexcept_move>);

// --- a parameter that only reads text --------------------------------------------------

[[gnu::noinline]] bool is_error(const std::string& line) { return line.starts_with("ERROR"); }
[[gnu::noinline]] bool is_error_view(std::string_view line) { return line.starts_with("ERROR"); }

void parameter_const_string_ref(benchmark::State& state)
{
  const char* line = "ERROR disk full on /dev/sda1";
  for (auto _ : state) {
    benchmark::DoNotOptimize(line);
    benchmark::DoNotOptimize(is_error(line));
  }
}
BENCHMARK(parameter_const_string_ref);

void parameter_string_view(benchmark::State& state)
{
  const char* line = "ERROR disk full on /dev/sda1";
  for (auto _ : state) {
    benchmark::DoNotOptimize(line);
    benchmark::DoNotOptimize(is_error_view(line));
  }
}
BENCHMARK(parameter_string_view);

// --- small-buffer types ----------------------------------------------------------------

// A thousand strings of the same length: one character decides whether each one allocates.
void copy_strings_of_length(benchmark::State& state)
{
  const std::vector<std::string> names(1000, std::string(static_cast<std::size_t>(state.range(0)), 'x'));
  for (auto _ : state) {
    auto copy = names;
    benchmark::DoNotOptimize(copy.data());
  }
}
BENCHMARK(copy_strings_of_length)->Arg(15)->Arg(16);

void function_small_capture(benchmark::State& state)
{
  double gain = 1.5, offset = 0.25;
  for (auto _ : state) {
    benchmark::DoNotOptimize(gain);
    std::function<double(double)> calibrate = [gain, offset](double x) { return x * gain + offset; };
    benchmark::DoNotOptimize(calibrate);
  }
}
BENCHMARK(function_small_capture);

void function_large_capture(benchmark::State& state)
{
  double gain = 1.5, offset = 0.25, limit = 100.0;
  for (auto _ : state) {
    benchmark::DoNotOptimize(gain);
    std::function<double(double)> calibrate = [gain, offset, limit](double x) {
      return std::min(x * gain + offset, limit);
    };
    benchmark::DoNotOptimize(calibrate);
  }
}
BENCHMARK(function_large_capture);

}  // namespace
