// Exercise: The session table
//
// A gateway keeps one session per connected device. For every incoming packet it looks the
// session up by the device id; once a second it walks over all sessions to expire the idle
// ones. Devices connect and disconnect a few times a minute, packets arrive by the million.
//
// The benchmark below reproduces the load, in a process whose heap has been in use for a
// while (see fragmented_heap in common.h, and try the benchmark without it).
//
// Choose the data structure for `session_table`. Keep its interface. Measure both
// operations, before and after, and explain what you see.
//
// Solution

#include "common.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <vector>

using device_id = std::uint32_t;

struct session {
  std::uint64_t last_seen = 0;
  std::uint64_t packets = 0;
};

// Sorted by id, in two parallel arrays: a lookup is a binary search over 4-byte ids (16 of
// them in a cache line), the walk is one sequential pass. Connecting moves the tail of both
// arrays, which is the expensive operation here, and by far the rarest.
class session_table {
  std::vector<device_id> ids_;
  std::vector<session> sessions_;
public:
  void connect(device_id id)
  {
    const auto it = std::ranges::lower_bound(ids_, id);
    if (it != ids_.end() && *it == id) return;
    sessions_.insert(sessions_.begin() + (it - ids_.begin()), session{});
    ids_.insert(it, id);
  }

  void disconnect(device_id id)
  {
    const auto it = std::ranges::lower_bound(ids_, id);
    if (it == ids_.end() || *it != id) return;
    sessions_.erase(sessions_.begin() + (it - ids_.begin()));
    ids_.erase(it);
  }

  [[nodiscard]] session* find(device_id id)
  {
    const auto it = std::ranges::lower_bound(ids_, id);
    return it != ids_.end() && *it == id ? &sessions_[static_cast<std::size_t>(it - ids_.begin())] : nullptr;
  }

  // calls f(id, session&) for every session
  template<typename F>
  void for_each(F&& f)
  {
    for (std::size_t i = 0; i < ids_.size(); ++i) f(ids_[i], sessions_[i]);
  }
};

// --- the load -------------------------------------------------------------------------

constexpr std::size_t devices = 100'000;

struct gateway {
  fragmented_heap heap{48, 4 * devices};
  session_table table;
  std::vector<device_id> ids;
  gateway() : ids(devices)
  {
    fast_rng rng;
    for (auto& id : ids) {
      id = static_cast<device_id>(rng());
      table.connect(id);
    }
  }
};

gateway& the_gateway()
{
  static gateway g;
  return g;
}

void packet_arrives(benchmark::State& state)
{
  auto& [heap, table, ids] = the_gateway();
  fast_rng rng(99);
  for (auto _ : state) {
    session* s = table.find(ids[rng() % devices]);
    ++s->packets;
    benchmark::DoNotOptimize(s);
  }
}
BENCHMARK(packet_arrives);

void expire_idle(benchmark::State& state)
{
  auto& [heap, table, ids] = the_gateway();
  for (auto _ : state) {
    std::size_t idle = 0;
    table.for_each([&](device_id, session& s) { idle += s.last_seen + 30 < s.packets; });
    benchmark::DoNotOptimize(idle);
  }
}
BENCHMARK(expire_idle)->Unit(benchmark::kMicrosecond);

void device_reconnects(benchmark::State& state)
{
  auto& [heap, table, ids] = the_gateway();
  fast_rng rng(7);
  for (auto _ : state) {
    const device_id id = ids[rng() % devices];
    table.disconnect(id);
    table.connect(id);
  }
}
BENCHMARK(device_reconnects)->Unit(benchmark::kMicrosecond);
