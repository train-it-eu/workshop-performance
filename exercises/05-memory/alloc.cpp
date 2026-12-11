// Chapter 5, dynamic memory: allocations that do not have to happen.

#include "common.h"
#include "pool.h"
#include <benchmark/benchmark.h>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <memory_resource>
#include <span>
#include <string>
#include <vector>

namespace {

// --- the cheapest case: allocate and free right away --------------------------------------

void malloc_free(benchmark::State& state)
{
  const auto bytes = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    void* p = std::malloc(bytes);
    benchmark::DoNotOptimize(p);
    std::free(p);
  }
}
BENCHMARK(malloc_free)->Arg(16)->Arg(64)->Arg(1024)->Arg(64 << 10)->Arg(1 << 20);

// --- a temporary container in a loop ----------------------------------------------------

struct sample {
  std::uint32_t channel;
  float value;
};

// decodes one frame into samples
std::vector<sample> decode(std::span<const std::uint8_t> frame)
{
  std::vector<sample> samples;
  for (std::size_t i = 0; i + 1 < frame.size(); i += 2)
    samples.push_back({.channel = frame[i], .value = static_cast<float>(frame[i + 1])});
  return samples;
}

// the same, into a container owned by the caller
void decode(std::span<const std::uint8_t> frame, std::vector<sample>& samples)
{
  samples.clear();   // the size becomes 0, the capacity stays
  for (std::size_t i = 0; i + 1 < frame.size(); i += 2)
    samples.push_back({.channel = frame[i], .value = static_cast<float>(frame[i + 1])});
}

std::vector<sample> decode_reserved(std::span<const std::uint8_t> frame)
{
  std::vector<sample> samples;
  samples.reserve(frame.size() / 2);
  for (std::size_t i = 0; i + 1 < frame.size(); i += 2)
    samples.push_back({.channel = frame[i], .value = static_cast<float>(frame[i + 1])});
  return samples;
}

std::vector<std::uint8_t> make_frame(std::size_t bytes)
{
  std::vector<std::uint8_t> frame(bytes);
  fast_rng rng;
  for (auto& b : frame) b = static_cast<std::uint8_t>(rng() % 64);
  return frame;
}

void new_vector_per_frame(benchmark::State& state)
{
  const auto frame = make_frame(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    const auto samples = decode(frame);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(new_vector_per_frame)->Arg(64)->Arg(2048);

void reserved_vector_per_frame(benchmark::State& state)
{
  const auto frame = make_frame(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    const auto samples = decode_reserved(frame);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(reserved_vector_per_frame)->Arg(64)->Arg(2048);

void reused_vector(benchmark::State& state)
{
  const auto frame = make_frame(static_cast<std::size_t>(state.range(0)));
  std::vector<sample> samples;
  for (auto _ : state) {
    decode(frame, samples);
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(reused_vector)->Arg(64)->Arg(2048);

// --- the small-buffer optimisation ------------------------------------------------------

void make_string(benchmark::State& state)
{
  const std::string text(static_cast<std::size_t>(state.range(0)), 'x');
  for (auto _ : state) {
    std::string copy(text);
    benchmark::DoNotOptimize(copy.data());
  }
}
BENCHMARK(make_string)->Arg(15)->Arg(16)->Arg(22)->Arg(23);

// --- std::pmr: the same container, memory from somewhere else -----------------------------

struct stats {
  std::uint32_t count = 0;
  float total = 0;
};

// statistics per channel for one batch of samples: a map that lives for one batch
float busiest_std(std::span<const sample> batch)
{
  std::map<std::uint32_t, stats> per_channel;
  for (const sample& s : batch) {
    stats& st = per_channel[s.channel];
    ++st.count;
    st.total += s.value;
  }
  float best = 0;
  for (const auto& [channel, st] : per_channel) best = std::max(best, st.total);
  return best;
}

float busiest_pmr(std::span<const sample> batch, std::pmr::memory_resource& memory)
{
  std::pmr::map<std::uint32_t, stats> per_channel(&memory);
  for (const sample& s : batch) {
    stats& st = per_channel[s.channel];
    ++st.count;
    st.total += s.value;
  }
  float best = 0;
  for (const auto& [channel, st] : per_channel) best = std::max(best, st.total);
  return best;
}

std::vector<sample> make_batch()
{
  std::vector<sample> batch(256);
  fast_rng rng;
  for (auto& s : batch) s = {.channel = static_cast<std::uint32_t>(rng() % 64), .value = 1.0f};
  return batch;
}

void map_default(benchmark::State& state)
{
  const auto batch = make_batch();
  for (auto _ : state) benchmark::DoNotOptimize(busiest_std(batch));
}
BENCHMARK(map_default);

void map_new_delete_resource(benchmark::State& state)
{
  const auto batch = make_batch();
  for (auto _ : state) benchmark::DoNotOptimize(busiest_pmr(batch, *std::pmr::new_delete_resource()));
}
BENCHMARK(map_new_delete_resource);

void map_monotonic(benchmark::State& state)
{
  const auto batch = make_batch();
  for (auto _ : state) {
    std::array<std::byte, 8192> buffer;   // on the stack, not initialised
    std::pmr::monotonic_buffer_resource arena(buffer.data(), buffer.size(),
                                              std::pmr::null_memory_resource());
    benchmark::DoNotOptimize(busiest_pmr(batch, arena));
  }
}
BENCHMARK(map_monotonic);

void map_pool(benchmark::State& state)
{
  const auto batch = make_batch();
  std::array<std::byte, 65536> buffer;
  std::pmr::monotonic_buffer_resource arena(buffer.data(), buffer.size(), std::pmr::null_memory_resource());
  std::pmr::unsynchronized_pool_resource pool(&arena);   // freed nodes are reused by the next batch
  for (auto _ : state) benchmark::DoNotOptimize(busiest_pmr(batch, pool));
}
BENCHMARK(map_pool);

// --- a fixed-size pool with an intrusive free list ----------------------------------------

struct event {
  std::uint64_t timestamp;
  std::uint32_t source;
  std::uint32_t kind;
  std::array<std::byte, 48> payload;
};
static_assert(sizeof(event) == 64);

constexpr std::size_t live_events = 4096;

// events are created and destroyed in no particular order, about 4000 alive at any time
void events_new_delete(benchmark::State& state)
{
  const fragmented_heap heap(sizeof(event), 100'000);
  std::vector<event*> live(live_events, nullptr);
  fast_rng rng;
  for (auto _ : state) {
    event*& slot = live[rng() % live_events];
    delete slot;
    slot = new event{.timestamp = 1, .source = 2, .kind = 3, .payload = {}};
    benchmark::DoNotOptimize(slot);
  }
  for (event* e : live) delete e;
}
BENCHMARK(events_new_delete);

void events_pool(benchmark::State& state)
{
  pool<event> events(live_events);
  std::vector<event*> live(live_events, nullptr);
  fast_rng rng;
  for (auto _ : state) {
    event*& slot = live[rng() % live_events];
    if (slot != nullptr) events.destroy(slot);
    slot = events.create(event{.timestamp = 1, .source = 2, .kind = 3, .payload = {}});
    benchmark::DoNotOptimize(slot);
  }
}
BENCHMARK(events_pool);

}  // namespace
