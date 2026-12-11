// Chapter 5, data layout: what the size and the arrangement of the data cost.

#include "common.h"
#include <benchmark/benchmark.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

// --- member order ---------------------------------------------------------------------

struct frame_padded {
  std::uint8_t type;
  std::uint32_t length;
  const std::byte* payload;
  std::uint16_t crc;
};
static_assert(sizeof(frame_padded) == 24);

struct frame_ordered {
  const std::byte* payload;
  std::uint32_t length;
  std::uint16_t crc;
  std::uint8_t type;
};
static_assert(sizeof(frame_ordered) == 16);

template<typename Frame>
std::uint64_t total_length(const std::vector<Frame>& frames)
{
  std::uint64_t total = 0;
  for (const Frame& f : frames) total += f.length;
  return total;
}

template<typename Frame>
void member_order(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  std::vector<Frame> frames(n);
  fast_rng rng;
  for (auto& f : frames) {
    f.type = static_cast<std::uint8_t>(rng() % 4);
    f.length = static_cast<std::uint32_t>(rng() % 1500);
    f.crc = static_cast<std::uint16_t>(rng());
    f.payload = nullptr;
  }
  for (auto _ : state) {
    benchmark::DoNotOptimize(frames.data());
    benchmark::DoNotOptimize(total_length(frames));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
  state.counters["MiB"] = static_cast<double>(n * sizeof(Frame)) / (1024.0 * 1024.0);
}
BENCHMARK(member_order<frame_padded>)->Arg(1 << 10)->Arg(1 << 16)->Arg(1 << 20)->Arg(1 << 24);
BENCHMARK(member_order<frame_ordered>)->Arg(1 << 10)->Arg(1 << 16)->Arg(1 << 20)->Arg(1 << 24);

// --- smaller types --------------------------------------------------------------------

template<typename T>
std::int64_t sum(const std::vector<T>& samples)
{
  std::int64_t total = 0;
  for (const T s : samples) total += s;
  return total;
}

template<typename T>
void sample_type(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  std::vector<T> samples(n);
  fast_rng rng;
  for (auto& s : samples) s = static_cast<T>(rng() % 100);
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(sum(samples));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
#define SAMPLE_SIZES RangeMultiplier(8)->Range(1 << 10, 1 << 25)
BENCHMARK(sample_type<std::int64_t>)->SAMPLE_SIZES;
BENCHMARK(sample_type<std::int32_t>)->SAMPLE_SIZES;
BENCHMARK(sample_type<std::int16_t>)->SAMPLE_SIZES;
BENCHMARK(sample_type<std::uint8_t>)->SAMPLE_SIZES;

// --- bit-fields -----------------------------------------------------------------------

enum class state : std::uint8_t { idle, active, failed };

struct widget_bytes {
  bool enabled;
  bool visible;
  state st;
};
static_assert(sizeof(widget_bytes) == 3);

struct widget_bits {
  bool enabled : 1;
  bool visible : 1;
  state st : 2;
};
static_assert(sizeof(widget_bits) == 1);

template<typename Widget>
std::size_t count_drawn(const std::vector<Widget>& widgets)
{
  std::size_t n = 0;
  for (const Widget& w : widgets) n += w.enabled & w.visible & (w.st == state::active);
  return n;
}

template<typename Widget>
void hide_all(std::vector<Widget>& widgets)
{
  for (Widget& w : widgets) w.visible = false;
}

template<typename Widget>
std::vector<Widget> make_widgets(std::size_t n)
{
  std::vector<Widget> widgets(n);
  fast_rng rng;
  for (auto& w : widgets) {
    const auto r = rng();
    w.enabled = (r & 1) != 0;
    w.visible = (r & 2) != 0;
    w.st = static_cast<state>((r >> 2) % 3);
  }
  return widgets;
}

template<typename Widget>
void bitfield_read(benchmark::State& state)
{
  auto widgets = make_widgets<Widget>(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    benchmark::DoNotOptimize(widgets.data());
    benchmark::DoNotOptimize(count_drawn(widgets));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(bitfield_read<widget_bytes>)->Arg(1 << 12)->Arg(1 << 24);
BENCHMARK(bitfield_read<widget_bits>)->Arg(1 << 12)->Arg(1 << 24);

template<typename Widget>
void bitfield_write(benchmark::State& state)
{
  auto widgets = make_widgets<Widget>(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    benchmark::DoNotOptimize(widgets.data());
    hide_all(widgets);
    benchmark::ClobberMemory();
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(bitfield_write<widget_bytes>)->Arg(1 << 12)->Arg(1 << 24);
BENCHMARK(bitfield_write<widget_bits>)->Arg(1 << 12)->Arg(1 << 24);

// --- hot and cold members -------------------------------------------------------------

struct sensor_whole {
  std::uint32_t id;
  float last_value;
  char name[32];
  char unit[8];
  double calibration[8];
  char location[64];
};
static_assert(sizeof(sensor_whole) == 176);

struct sensor_details {
  char name[32];
  char unit[8];
  double calibration[8];
  char location[64];
};

struct sensor_split {
  std::uint32_t id;
  float last_value;
  std::unique_ptr<sensor_details> details;
};
static_assert(sizeof(sensor_split) == 16);

template<typename Sensor>
float max_value(const std::vector<Sensor>& sensors)
{
  float result = sensors.front().last_value;
  for (const Sensor& s : sensors)
    if (s.last_value > result) result = s.last_value;
  return result;
}

void hot_cold_whole(benchmark::State& state)
{
  std::vector<sensor_whole> sensors(static_cast<std::size_t>(state.range(0)));
  fast_rng rng;
  for (auto& s : sensors) s.last_value = static_cast<float>(rng() % 1000);
  for (auto _ : state) {
    benchmark::DoNotOptimize(sensors.data());
    benchmark::DoNotOptimize(max_value(sensors));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(hot_cold_whole)->Arg(1 << 8)->Arg(1 << 12)->Arg(1 << 16)->Arg(1 << 20);

void hot_cold_split(benchmark::State& state)
{
  std::vector<sensor_split> sensors(static_cast<std::size_t>(state.range(0)));
  fast_rng rng;
  for (auto& s : sensors) {
    s.last_value = static_cast<float>(rng() % 1000);
    s.details = std::make_unique<sensor_details>();
  }
  for (auto _ : state) {
    benchmark::DoNotOptimize(sensors.data());
    benchmark::DoNotOptimize(max_value(sensors));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(hot_cold_split)->Arg(1 << 8)->Arg(1 << 12)->Arg(1 << 16)->Arg(1 << 20);

// --- array of structs, struct of arrays -----------------------------------------------

struct particle {
  float x, y, z;
  float vx, vy, vz;
  float mass;
  std::uint32_t material;
};
static_assert(sizeof(particle) == 32);

struct particles {
  std::vector<float> x, y, z;
  std::vector<float> vx, vy, vz;
  std::vector<float> mass;
  std::vector<std::uint32_t> material;

  explicit particles(std::size_t n) : x(n), y(n), z(n), vx(n), vy(n), vz(n), mass(n), material(n) {}
};

// one field of every element
std::size_t count_of(const std::vector<particle>& ps, std::uint32_t material)
{
  std::size_t n = 0;
  for (const particle& p : ps) n += p.material == material;
  return n;
}

std::size_t count_of(const particles& ps, std::uint32_t material)
{
  std::size_t n = 0;
  for (const std::uint32_t m : ps.material) n += m == material;
  return n;
}

// most fields of every element
void advance(std::vector<particle>& ps, float dt)
{
  for (particle& p : ps) {
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.z += p.vz * dt;
  }
}

void advance(particles& ps, float dt)
{
  const std::size_t n = ps.x.size();
  for (std::size_t i = 0; i < n; ++i) {
    ps.x[i] += ps.vx[i] * dt;
    ps.y[i] += ps.vy[i] * dt;
    ps.z[i] += ps.vz[i] * dt;
  }
}

// every field of one element, picked at random
double kinetic_energy(const std::vector<particle>& ps, std::uint32_t i)
{
  const particle& p = ps[i];
  return 0.5 * p.mass * (p.vx * p.vx + p.vy * p.vy + p.vz * p.vz) + p.x + p.y + p.z + p.material;
}

double kinetic_energy(const particles& ps, std::uint32_t i)
{
  return 0.5 * ps.mass[i] * (ps.vx[i] * ps.vx[i] + ps.vy[i] * ps.vy[i] + ps.vz[i] * ps.vz[i]) +
         ps.x[i] + ps.y[i] + ps.z[i] + ps.material[i];
}

std::vector<particle> make_aos(std::size_t n)
{
  std::vector<particle> ps(n);
  fast_rng rng;
  for (auto& p : ps) {
    p = {.x = 1, .y = 2, .z = 3, .vx = 0.1f, .vy = 0.2f, .vz = 0.3f,
         .mass = static_cast<float>(rng() % 10), .material = static_cast<std::uint32_t>(rng() % 8)};
  }
  return ps;
}

particles make_soa(std::size_t n)
{
  particles ps(n);
  const auto aos = make_aos(n);
  for (std::size_t i = 0; i < n; ++i) {
    ps.x[i] = aos[i].x, ps.y[i] = aos[i].y, ps.z[i] = aos[i].z;
    ps.vx[i] = aos[i].vx, ps.vy[i] = aos[i].vy, ps.vz[i] = aos[i].vz;
    ps.mass[i] = aos[i].mass, ps.material[i] = aos[i].material;
  }
  return ps;
}

#define PARTICLE_SIZES RangeMultiplier(8)->Range(1 << 10, 1 << 22)

template<auto Make>
void one_field(benchmark::State& state)
{
  auto ps = Make(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    benchmark::DoNotOptimize(&ps);
    benchmark::DoNotOptimize(count_of(ps, 3));
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(one_field<make_aos>)->PARTICLE_SIZES;
BENCHMARK(one_field<make_soa>)->PARTICLE_SIZES;

template<auto Make>
void most_fields(benchmark::State& state)
{
  auto ps = Make(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    advance(ps, 0.01f);
    benchmark::DoNotOptimize(&ps);
    benchmark::ClobberMemory();
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(most_fields<make_aos>)->PARTICLE_SIZES;
BENCHMARK(most_fields<make_soa>)->PARTICLE_SIZES;

template<auto Make>
void whole_element_at_random(benchmark::State& state)
{
  const auto n = static_cast<std::size_t>(state.range(0));
  auto ps = Make(n);
  const auto order = shuffled_indices(n);
  for (auto _ : state) {
    double total = 0;
    for (const std::uint32_t i : order) total += kinetic_energy(ps, i);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(whole_element_at_random<make_aos>)->PARTICLE_SIZES;
BENCHMARK(whole_element_at_random<make_soa>)->PARTICLE_SIZES;
