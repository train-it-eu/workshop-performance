// Passing a callable: a template parameter, a non-owning reference, and std::function.
// The numbers on the slides about callables come from this file.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <functional>
#include <memory>
#include <random>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t count = 8192;

// A minimal non-owning callable reference, in the spirit of C++26 std::function_ref:
// two pointers, no allocation, and it must not outlive the callable it refers to.
template<typename Signature>
class function_ref;

template<typename R, typename... Args>
class function_ref<R(Args...)> {
  void* object_;
  R (*thunk_)(void*, Args...);
public:
  template<typename F>
    requires std::is_invocable_r_v<R, F&, Args...> && (!std::is_same_v<std::remove_cvref_t<F>, function_ref>)
  function_ref(F&& f) noexcept
      : object_(const_cast<void*>(static_cast<const void*>(std::addressof(f)))),
        thunk_([](void* object, Args... args) -> R {
          return (*static_cast<std::remove_reference_t<F>*>(object))(std::forward<Args>(args)...);
        })
  {
  }
  R operator()(Args... args) const { return thunk_(object_, std::forward<Args>(args)...); }
};

// --- three ways to take the same callable ------------------------------------------------

template<typename F>
[[gnu::noinline]] void apply_template(const std::vector<double>& in, std::vector<double>& out, F f)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = f(in[i]);
}

[[gnu::noinline]] void apply_function_ref(const std::vector<double>& in, std::vector<double>& out,
                                          function_ref<double(double)> f)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = f(in[i]);
}

[[gnu::noinline]] void apply_std_function(const std::vector<double>& in, std::vector<double>& out,
                                          const std::function<double(double)>& f)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = f(in[i]);
}

std::vector<double> make_samples()
{
  std::vector<double> samples(count);
  std::mt19937 gen(42);
  std::uniform_real_distribution<double> dist(0.0, 1.0);
  for (auto& s : samples) s = dist(gen);
  return samples;
}

void callable_template(benchmark::State& state)
{
  const auto in = make_samples();
  std::vector<double> out(count);
  const double gain = 1.5, offset = 0.25;
  for (auto _ : state) {
    apply_template(in, out, [=](double x) { return x * gain + offset; });
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(callable_template);

void callable_function_ref(benchmark::State& state)
{
  const auto in = make_samples();
  std::vector<double> out(count);
  const double gain = 1.5, offset = 0.25;
  const auto calibrate = [=](double x) { return x * gain + offset; };
  for (auto _ : state) {
    function_ref<double(double)> f = calibrate;
    benchmark::DoNotOptimize(f);  // the callee must not learn which callable it got
    apply_function_ref(in, out, f);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(callable_function_ref);

void callable_std_function(benchmark::State& state)
{
  const auto in = make_samples();
  std::vector<double> out(count);
  const double gain = 1.5, offset = 0.25;
  std::function<double(double)> f = [=](double x) { return x * gain + offset; };
  for (auto _ : state) {
    benchmark::DoNotOptimize(f);
    apply_std_function(in, out, f);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(callable_std_function);

// --- the cost of making one: a callback handed over once per call ------------------------

[[gnu::noinline]] double once_function_ref(double x, function_ref<double(double)> f) { return f(x); }
[[gnu::noinline]] double once_std_function(double x, const std::function<double(double)>& f) { return f(x); }

void handover_function_ref(benchmark::State& state)
{
  const double gain = 1.5, offset = 0.25, limit = 100.0;
  for (auto _ : state) {
    auto y = once_function_ref(2.0, [=](double x) { return std::min(x * gain + offset, limit); });
    benchmark::DoNotOptimize(y);
  }
}
BENCHMARK(handover_function_ref);

void handover_std_function(benchmark::State& state)
{
  const double gain = 1.5, offset = 0.25, limit = 100.0;
  for (auto _ : state) {
    auto y = once_std_function(2.0, [=](double x) { return std::min(x * gain + offset, limit); });
    benchmark::DoNotOptimize(y);
  }
}
BENCHMARK(handover_std_function);

}  // namespace
