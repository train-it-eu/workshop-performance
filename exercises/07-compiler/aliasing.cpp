// What the compiler cannot prove: two names that may refer to the same memory.
// Every pair below computes the same result; the second version tells the compiler
// what the programmer already knew.

#include <benchmark/benchmark.h>
#include <cstddef>
#include <span>
#include <vector>

// --- a reference parameter that may refer to an element of the buffer
[[gnu::noinline]] void amplify(std::span<float> samples, const float& gain)
{
  for (float& sample : samples) sample *= gain;
}

[[gnu::noinline]] void amplify_by_value(std::span<float> samples, float gain)
{
  for (float& sample : samples) sample *= gain;
}

// --- two buffers that may overlap
[[gnu::noinline]] void mix(float* out, const float* a, const float* b, std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) out[i] = a[i] + b[i];
}

[[gnu::noinline]] void mix_restrict(float* __restrict__ out, const float* a, const float* b,
                                    std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) out[i] = a[i] + b[i];
}

// --- a member read through this, next to a buffer of the same type
class gain_stage {
  std::vector<float> buffer_;
  float gain_;
public:
  gain_stage(std::size_t size, float gain) : buffer_(size, 1.0f), gain_(gain) {}
  float* data() { return buffer_.data(); }

  [[gnu::noinline]] void run()
  {
    for (std::size_t i = 0; i < buffer_.size(); ++i) buffer_[i] *= gain_;
  }

  [[gnu::noinline]] void run_local()
  {
    const float gain = gain_;
    for (float& sample : buffer_) sample *= gain;
  }
};

// --- a global updated in the loop
std::size_t frames_processed = 0;

[[gnu::noinline]] void copy_frames(std::size_t* out, const std::size_t* in, std::size_t count)
{
  for (std::size_t i = 0; i < count; ++i) {
    out[i] = in[i] + 1;
    ++frames_processed;
  }
}

[[gnu::noinline]] void copy_frames_local(std::size_t* out, const std::size_t* in,
                                         std::size_t count)
{
  std::size_t processed = frames_processed;
  for (std::size_t i = 0; i < count; ++i) {
    out[i] = in[i] + 1;
    ++processed;
  }
  frames_processed = processed;
}

// --- the benchmarks
constexpr std::size_t buffer_size = 4096;

template<auto Amplify>
void amplify_buffer(benchmark::State& state)
{
  std::vector<float> samples(buffer_size, 1.0f);
  float gain = 1.0001f;
  for (auto _ : state) {
    benchmark::DoNotOptimize(gain);
    Amplify(samples, gain);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(amplify_buffer<amplify>);
BENCHMARK(amplify_buffer<amplify_by_value>);

template<auto Mix>
void mix_buffers(benchmark::State& state)
{
  std::vector<float> a(buffer_size, 1.0f), b(buffer_size, 2.0f), out(buffer_size);
  for (auto _ : state) {
    benchmark::DoNotOptimize(a.data());
    Mix(out.data(), a.data(), b.data(), buffer_size);
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(mix_buffers<mix>);
BENCHMARK(mix_buffers<mix_restrict>);

template<auto Run>
void run_gain_stage(benchmark::State& state)
{
  gain_stage stage{buffer_size, 1.0001f};
  for (auto _ : state) {
    (stage.*Run)();
    benchmark::DoNotOptimize(stage.data());
  }
}
BENCHMARK(run_gain_stage<&gain_stage::run>);
BENCHMARK(run_gain_stage<&gain_stage::run_local>);

template<auto Copy>
void copy_with_counter(benchmark::State& state)
{
  std::vector<std::size_t> in(buffer_size, 1), out(buffer_size);
  for (auto _ : state) {
    benchmark::DoNotOptimize(in.data());
    Copy(out.data(), in.data(), buffer_size);
    benchmark::DoNotOptimize(out.data());
  }
}
BENCHMARK(copy_with_counter<copy_frames>);
BENCHMARK(copy_with_counter<copy_frames_local>);
