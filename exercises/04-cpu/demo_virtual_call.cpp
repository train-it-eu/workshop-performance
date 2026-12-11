// "How much slower is a call to a virtual function than a call to a regular one?"
// Every answer of the poll, measured. The numbers on the slides come from this file.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

namespace {

constexpr std::size_t count = 8192;

struct sensor {
  double gain = 1.5;
  double offset = 0.25;
  virtual ~sensor() = default;

  // cheap: a multiplication and an addition
  [[nodiscard]] virtual double calibrate_virtual(double raw) const { return raw * gain + offset; }
  [[nodiscard]] double calibrate_inline(double raw) const { return raw * gain + offset; }
  [[nodiscard, gnu::noinline]] double calibrate_call(double raw) const { return raw * gain + offset; }

  // medium: a square root
  [[nodiscard]] virtual double scale_virtual(double raw) const { return std::sqrt(raw * gain) + offset; }
  [[nodiscard, gnu::noinline]] double scale_call(double raw) const { return std::sqrt(raw * gain) + offset; }

  // expensive: the body dwarfs the call
  [[nodiscard]] virtual double linearize_virtual(double raw) const { return std::log(raw) * gain + offset; }
  [[nodiscard, gnu::noinline]] double linearize_call(double raw) const { return std::log(raw) * gain + offset; }
};

struct thermometer : sensor {
  [[nodiscard]] double calibrate_virtual(double raw) const override { return raw * gain - offset; }
};
struct barometer : sensor {
  [[nodiscard]] double calibrate_virtual(double raw) const override { return raw * offset + gain; }
};
struct hygrometer : sensor {
  [[nodiscard]] double calibrate_virtual(double raw) const override { return (raw + offset) * gain; }
};

struct sealed_sensor final : sensor {};

std::vector<double> make_raw()
{
  std::vector<double> raw(count);
  std::mt19937 gen(42);
  std::uniform_real_distribution<double> dist(1.0, 100.0);
  for (auto& r : raw) r = dist(gen);
  return raw;
}

// The optimizer must not learn the dynamic type.
[[gnu::noinline]] std::unique_ptr<sensor> make_sensor() { return std::make_unique<sensor>(); }

// --- one object, a cheap body ------------------------------------------------------------

[[gnu::noinline]] void run_inline(const sensor& s, const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.calibrate_inline(raw[i]);
}

[[gnu::noinline]] void run_call(const sensor& s, const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.calibrate_call(raw[i]);
}

[[gnu::noinline]] void run_virtual(const sensor& s, const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.calibrate_virtual(raw[i]);
}

[[gnu::noinline]] void run_final(const sealed_sensor& s, const std::vector<double>& raw,
                                 std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.calibrate_virtual(raw[i]);
}

template<auto Run>
void cheap_body(benchmark::State& state)
{
  const auto raw = make_raw();
  std::vector<double> out(count);
  const auto s = make_sensor();
  for (auto _ : state) {
    Run(*s, raw, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(cheap_body<run_inline>);
BENCHMARK(cheap_body<run_call>);
BENCHMARK(cheap_body<run_virtual>);

void cheap_body_final(benchmark::State& state)
{
  const auto raw = make_raw();
  std::vector<double> out(count);
  const sealed_sensor s;
  for (auto _ : state) {
    run_final(s, raw, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(cheap_body_final);

// --- one object, an expensive body -------------------------------------------------------

[[gnu::noinline]] void run_log_call(const sensor& s, const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.linearize_call(raw[i]);
}

[[gnu::noinline]] void run_log_virtual(const sensor& s, const std::vector<double>& raw,
                                       std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.linearize_virtual(raw[i]);
}

[[gnu::noinline]] void run_sqrt_call(const sensor& s, const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.scale_call(raw[i]);
}

[[gnu::noinline]] void run_sqrt_virtual(const sensor& s, const std::vector<double>& raw,
                                        std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.scale_virtual(raw[i]);
}

template<auto Run>
void expensive_body(benchmark::State& state)
{
  const auto raw = make_raw();
  std::vector<double> out(count);
  const auto s = make_sensor();
  for (auto _ : state) {
    Run(*s, raw, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(expensive_body<run_sqrt_call>);
BENCHMARK(expensive_body<run_sqrt_virtual>);
BENCHMARK(expensive_body<run_log_call>);
BENCHMARK(expensive_body<run_log_virtual>);

// --- many objects of four types: the target of the call changes --------------------------

std::vector<std::unique_ptr<sensor>> make_sensors()
{
  std::vector<std::unique_ptr<sensor>> sensors;
  std::mt19937 gen(7);
  std::uniform_int_distribution<int> kind(0, 3);
  for (std::size_t i = 0; i < count; ++i) {
    switch (kind(gen)) {
      case 0: sensors.push_back(std::make_unique<sensor>()); break;
      case 1: sensors.push_back(std::make_unique<thermometer>()); break;
      case 2: sensors.push_back(std::make_unique<barometer>()); break;
      default: sensors.push_back(std::make_unique<hygrometer>()); break;
    }
  }
  return sensors;
}

[[gnu::noinline]] void run_each_virtual(const std::vector<std::unique_ptr<sensor>>& sensors,
                                        const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = sensors[i]->calibrate_virtual(raw[i]);
}

[[gnu::noinline]] void run_each_inline(const std::vector<std::unique_ptr<sensor>>& sensors,
                                       const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = sensors[i]->calibrate_inline(raw[i]);
}

template<auto Run>
void many_objects(benchmark::State& state)
{
  const auto raw = make_raw();
  std::vector<double> out(count);
  const auto sensors = make_sensors();
  for (auto _ : state) {
    Run(sensors, raw, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(many_objects<run_each_inline>);
BENCHMARK(many_objects<run_each_virtual>);

// --- the regular function that usually replaces it: a type code and a switch -------------

enum class kind : std::uint8_t { plain, thermometer, barometer, hygrometer };

struct tagged_sensor {
  kind type;
  double gain = 1.5;
  double offset = 0.25;
};

[[gnu::noinline]] double calibrate(const tagged_sensor& s, double raw)
{
  if (s.type == kind::plain) return raw * s.gain + s.offset;
  if (s.type == kind::thermometer) return raw * s.gain - s.offset;
  if (s.type == kind::barometer) return raw * s.offset + s.gain;
  return (raw + s.offset) * s.gain;
}

[[gnu::noinline]] void run_each_tagged(const std::vector<tagged_sensor>& sensors, const std::vector<double>& raw,
                                       std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = calibrate(sensors[i], raw[i]);
}

void many_objects_if_chain(benchmark::State& state)
{
  const auto raw = make_raw();
  std::vector<double> out(count);
  std::vector<tagged_sensor> sensors(count);
  std::mt19937 gen(7);
  std::uniform_int_distribution<int> dist(0, 3);
  for (auto& s : sensors) s.type = static_cast<kind>(dist(gen));
  for (auto _ : state) {
    run_each_tagged(sensors, raw, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(many_objects_if_chain);

// --- static polymorphism: the type is a template parameter, the call is resolved at compile time

// CRTP: the base class knows the derived type.
template<typename Derived>
struct sensor_crtp {
  [[nodiscard]] double calibrate(double raw) const { return static_cast<const Derived&>(*this).do_calibrate(raw); }
};

struct thermometer_crtp : sensor_crtp<thermometer_crtp> {
  double gain = 1.5;
  double offset = 0.25;
  [[nodiscard]] double do_calibrate(double raw) const { return raw * gain + offset; }
};

// C++23: an explicit object parameter deduces the derived type, with no template on the base.
struct sensor_this {
  [[nodiscard]] double calibrate(this const auto& self, double raw) { return self.do_calibrate(raw); }
};

struct thermometer_this : sensor_this {
  double gain = 1.5;
  double offset = 0.25;
  [[nodiscard]] double do_calibrate(double raw) const { return raw * gain + offset; }
};

template<typename Sensor>
[[gnu::noinline]] void run_static(const Sensor& s, const std::vector<double>& raw, std::vector<double>& out)
{
  for (std::size_t i = 0; i < raw.size(); ++i) out[i] = s.calibrate(raw[i]);
}

template<typename Sensor>
void static_polymorphism(benchmark::State& state)
{
  const auto raw = make_raw();
  std::vector<double> out(count);
  Sensor s;
  benchmark::DoNotOptimize(s);
  for (auto _ : state) {
    run_static(s, raw, out);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(static_polymorphism<thermometer_crtp>);
BENCHMARK(static_polymorphism<thermometer_this>);

}  // namespace
