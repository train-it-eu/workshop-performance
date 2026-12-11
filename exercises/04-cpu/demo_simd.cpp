// SIMD: the peak and the sum of an audio buffer, scalar, auto-vectorized and with explicit SIMD.
// The numbers on the slides of the "SIMD" section come from this file. It is built twice:
// demo_simd for the baseline x86-64 (SSE2, 4 floats per register) and demo_simd_avx2 (8 floats).

#include <benchmark/benchmark.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <experimental/simd>
#include <random>
#include <span>
#include <vector>

namespace stdx = std::experimental;

namespace {

constexpr std::size_t count = 4096 + 3;  // not a multiple of the register width, on purpose

std::vector<float> make_buffer()
{
  std::vector<float> buffer(count);
  std::mt19937 gen(42);
  std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
  for (auto& s : buffer) s = dist(gen);
  return buffer;
}

// --- a loop the compiler vectorizes, and one it must not ---------------------------------

[[gnu::noinline]] void apply_gain(std::span<const float> in, std::span<float> out, float gain)
{
  for (std::size_t i = 0; i < in.size(); ++i) out[i] = in[i] * gain;
}

[[gnu::noinline]] float sum_scalar(std::span<const float> samples)
{
  float sum = 0.0f;
  for (const float s : samples) sum += s;
  return sum;
}

// --- the same sum with explicit SIMD -----------------------------------------------------

[[gnu::noinline]] float sum_simd(std::span<const float> samples)
{
  using floats = stdx::native_simd<float>;
  floats acc = 0.0f;
  std::size_t i = 0;
  for (; i + floats::size() <= samples.size(); i += floats::size())
    acc += floats(&samples[i], stdx::element_aligned);  // vertical: lane by lane
  float sum = stdx::reduce(acc);                         // horizontal: once, at the end
  for (; i < samples.size(); ++i) sum += samples[i];     // the remainder
  return sum;
}

// Two independent accumulators: the dependency chain is still there, per register.
[[gnu::noinline]] float sum_simd_2(std::span<const float> samples)
{
  using floats = stdx::native_simd<float>;
  constexpr std::size_t width = floats::size();
  floats acc0 = 0.0f, acc1 = 0.0f;
  std::size_t i = 0;
  for (; i + 2 * width <= samples.size(); i += 2 * width) {
    acc0 += floats(&samples[i], stdx::element_aligned);
    acc1 += floats(&samples[i + width], stdx::element_aligned);
  }
  float sum = stdx::reduce(acc0 + acc1);
  for (; i < samples.size(); ++i) sum += samples[i];
  return sum;
}

// The order of composition: a horizontal operation inside the loop.
[[gnu::noinline]] float sum_simd_reduce_inside(std::span<const float> samples)
{
  using floats = stdx::native_simd<float>;
  float sum = 0.0f;
  std::size_t i = 0;
  for (; i + floats::size() <= samples.size(); i += floats::size())
    sum += stdx::reduce(floats(&samples[i], stdx::element_aligned));
  for (; i < samples.size(); ++i) sum += samples[i];
  return sum;
}

template<auto Sum>
void sum(benchmark::State& state)
{
  const auto buffer = make_buffer();
  for (auto _ : state) {
    auto result = Sum(buffer);
    benchmark::DoNotOptimize(result);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(sum<sum_scalar>);
BENCHMARK(sum<sum_simd>);
BENCHMARK(sum<sum_simd_2>);
BENCHMARK(sum<sum_simd_reduce_inside>);

void gain(benchmark::State& state)
{
  const auto buffer = make_buffer();
  std::vector<float> out(count);
  for (auto _ : state) {
    apply_gain(buffer, out, 0.5f);
    benchmark::DoNotOptimize(out.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(gain);

// --- masks: how many samples clip, and limiting them -------------------------------------

[[gnu::noinline]] std::size_t count_clipped_scalar(std::span<const float> samples, float limit)
{
  std::size_t clipped = 0;
  for (const float s : samples) {
    if (std::abs(s) > limit) ++clipped;
  }
  return clipped;
}

[[gnu::noinline]] std::size_t count_clipped_simd(std::span<const float> samples, float limit)
{
  using floats = stdx::native_simd<float>;
  std::size_t clipped = 0;
  std::size_t i = 0;
  for (; i + floats::size() <= samples.size(); i += floats::size()) {
    const floats v(&samples[i], stdx::element_aligned);
    const auto over = stdx::abs(v) > limit;                      // a mask: one bool per lane
    clipped += static_cast<std::size_t>(stdx::popcount(over));
  }
  for (; i < samples.size(); ++i) clipped += std::abs(samples[i]) > limit;
  return clipped;
}

template<auto Count>
void clipped(benchmark::State& state)
{
  const auto buffer = make_buffer();
  for (auto _ : state) {
    auto result = Count(buffer, 0.5f);
    benchmark::DoNotOptimize(result);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(clipped<count_clipped_scalar>);
BENCHMARK(clipped<count_clipped_simd>);

// A soft limiter with a data-dependent choice per sample.
[[gnu::noinline]] void limit_scalar(std::span<float> samples, float limit)
{
  for (float& s : samples) {
    if (s > limit)
      s = limit + (s - limit) * 0.25f;
    else if (s < -limit)
      s = -limit + (s + limit) * 0.25f;
  }
}

[[gnu::noinline]] void limit_simd(std::span<float> samples, float limit)
{
  using floats = stdx::native_simd<float>;
  std::size_t i = 0;
  for (; i + floats::size() <= samples.size(); i += floats::size()) {
    floats v(&samples[i], stdx::element_aligned);
    stdx::where(v > limit, v) = limit + (v - limit) * 0.25f;     // both sides are computed,
    stdx::where(v < -limit, v) = -limit + (v + limit) * 0.25f;   // the mask selects per lane
    v.copy_to(&samples[i], stdx::element_aligned);
  }
  for (; i < samples.size(); ++i) {
    float& s = samples[i];
    if (s > limit)
      s = limit + (s - limit) * 0.25f;
    else if (s < -limit)
      s = -limit + (s + limit) * 0.25f;
  }
}

template<auto Limit>
void limiter(benchmark::State& state)
{
  const auto source = make_buffer();
  auto buffer = source;
  for (auto _ : state) {
    std::ranges::copy(source, buffer.begin());
    Limit(buffer, 0.5f);
    benchmark::DoNotOptimize(buffer.data());
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(limiter<limit_scalar>);
BENCHMARK(limiter<limit_simd>);

// --- function multiversioning: one source, a clone per instruction set, chosen at start-up

// The correlation of integer samples with a reference: baseline x86-64 (SSE2) has no 32-bit
// vector multiplication, AVX2 does.
[[gnu::noinline]] std::int32_t correlate_baseline(std::span<const std::int32_t> a, std::span<const std::int32_t> b)
{
  std::int32_t sum = 0;
  for (std::size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
  return sum;
}

[[gnu::target_clones("default", "avx2")]]
std::int32_t correlate_clones(std::span<const std::int32_t> a, std::span<const std::int32_t> b)
{
  std::int32_t sum = 0;
  for (std::size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
  return sum;
}

template<auto Correlate>
void correlate(benchmark::State& state)
{
  const std::vector<std::int32_t> a(2048, 3), b(2048, 5);
  for (auto _ : state) {
    auto result = Correlate(a, b);
    benchmark::DoNotOptimize(result);
  }
  state.SetItemsProcessed(state.iterations() * 2048);
}
BENCHMARK(correlate<correlate_baseline>);
BENCHMARK(correlate<correlate_clones>);

}  // namespace
