// Exercise: Guess, then measure
//
// A telemetry gateway receives frames from sensor channels. For every frame it looks up
// the calibration of the channel the frame came from, by the channel's id.
//
// Four engineers proposed four containers for that lookup. Before you run anything:
// write down which one you expect to be the fastest for 4 channels, and for 4096.
// Then measure, and compare the result with what you wrote down.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <map>
#include <random>
#include <ranges>
#include <unordered_map>
#include <utility>
#include <vector>

struct calibration {
  double gain = 1.0;
  double offset = 0.0;
};

using channel_id = std::uint32_t;

// --- the four proposals -------------------------------------------------------------

class tree_lookup {
  std::map<channel_id, calibration> data_;
public:
  void add(channel_id id, calibration c) { data_.emplace(id, c); }
  void done() {}
  [[nodiscard]] const calibration* find(channel_id id) const
  {
    const auto it = data_.find(id);
    return it != data_.end() ? &it->second : nullptr;
  }
};

class hash_lookup {
  std::unordered_map<channel_id, calibration> data_;
public:
  void add(channel_id id, calibration c) { data_.emplace(id, c); }
  void done() {}
  [[nodiscard]] const calibration* find(channel_id id) const
  {
    const auto it = data_.find(id);
    return it != data_.end() ? &it->second : nullptr;
  }
};

class sorted_lookup {
  std::vector<std::pair<channel_id, calibration>> data_;
public:
  void add(channel_id id, calibration c) { data_.emplace_back(id, c); }
  void done() { std::ranges::sort(data_, {}, &std::pair<channel_id, calibration>::first); }
  [[nodiscard]] const calibration* find(channel_id id) const
  {
    const auto it = std::ranges::lower_bound(data_, id, {}, &std::pair<channel_id, calibration>::first);
    return it != data_.end() && it->first == id ? &it->second : nullptr;
  }
};

class linear_lookup {
  std::vector<std::pair<channel_id, calibration>> data_;
public:
  void add(channel_id id, calibration c) { data_.emplace_back(id, c); }
  void done() {}
  [[nodiscard]] const calibration* find(channel_id id) const
  {
    const auto it = std::ranges::find(data_, id, &std::pair<channel_id, calibration>::first);
    return it != data_.end() ? &it->second : nullptr;
  }
};

// --- the measurement ----------------------------------------------------------------

// Channel ids as a real device hands them out: unique, in no particular order.
std::vector<channel_id> make_ids(std::size_t count)
{
  std::vector<channel_id> ids(count);
  std::ranges::iota(ids, channel_id{1000});
  std::ranges::shuffle(ids, std::mt19937{42});
  return ids;
}

template<typename Lookup>
void lookup(benchmark::State& state)
{
  const auto ids = make_ids(static_cast<std::size_t>(state.range(0)));
  Lookup table;
  for (const channel_id id : ids) table.add(id, {.gain = 2.0, .offset = 0.5});
  table.done();

  // Frames arrive from the channels in an order nobody can predict.
  auto frames = ids;
  std::ranges::shuffle(frames, std::mt19937{7});

  for (auto _ : state) {
    for (const channel_id id : frames) benchmark::DoNotOptimize(table.find(id));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}

BENCHMARK(lookup<tree_lookup>)->RangeMultiplier(4)->Range(4, 4096);
BENCHMARK(lookup<hash_lookup>)->RangeMultiplier(4)->Range(4, 4096);
BENCHMARK(lookup<sorted_lookup>)->RangeMultiplier(4)->Range(4, 4096);
BENCHMARK(lookup<linear_lookup>)->RangeMultiplier(4)->Range(4, 4096);
