// Measurements behind the trade-off slides.

#include "tsc_clock.h"
#include <benchmark/benchmark.h>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace {

// --- Compute less or store more -----------------------------------------------------------

std::vector<std::uint8_t> make_image(std::size_t pixels)
{
  std::vector<std::uint8_t> image(pixels);
  std::mt19937 rng(1);
  for (auto& p : image) p = static_cast<std::uint8_t>(rng());
  return image;
}

std::uint8_t gamma_computed(std::uint8_t value)
{
  return static_cast<std::uint8_t>(std::lround(255.0 * std::pow(value / 255.0, 1.0 / 2.2)));
}

// An expensive function of a small domain: gamma correction of an 8-bit pixel.
void gamma_compute(benchmark::State& state)
{
  auto image = make_image(1 << 16);
  for (auto _ : state) {
    for (auto& pixel : image) pixel = gamma_computed(pixel);
    benchmark::DoNotOptimize(image.data());
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(image.size()));
}
BENCHMARK(gamma_compute);

void gamma_table(benchmark::State& state)
{
  auto image = make_image(1 << 16);
  std::array<std::uint8_t, 256> table;
  for (std::size_t i = 0; i < table.size(); ++i) table[i] = gamma_computed(static_cast<std::uint8_t>(i));
  for (auto _ : state) {
    benchmark::DoNotOptimize(table.data());
    for (auto& pixel : image) pixel = table[pixel];
    benchmark::DoNotOptimize(image.data());
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(image.size()));
}
BENCHMARK(gamma_table);

// A cheap function of a large domain: the checksum digit of a 24-bit id.
std::uint8_t check_digit(std::uint32_t id)
{
  return static_cast<std::uint8_t>((id * 2654435761u >> 24) % 10);
}

std::vector<std::uint32_t> make_ids(std::size_t count)
{
  std::vector<std::uint32_t> ids(count);
  std::mt19937 rng(2);
  for (auto& id : ids) id = rng() & 0xFFFFFF;
  return ids;
}

void digit_compute(benchmark::State& state)
{
  const auto ids = make_ids(1 << 16);
  for (auto _ : state) {
    std::uint64_t sum = 0;
    for (const auto id : ids) sum += check_digit(id);
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(ids.size()));
}
BENCHMARK(digit_compute);

void digit_table(benchmark::State& state)
{
  const auto ids = make_ids(1 << 16);
  std::vector<std::uint8_t> table(1 << 24);   // 16 MiB: one byte per possible id
  for (std::uint32_t id = 0; id < table.size(); ++id) table[id] = check_digit(id);
  for (auto _ : state) {
    benchmark::DoNotOptimize(table.data());
    std::uint64_t sum = 0;
    for (const auto id : ids) sum += table[id];
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(ids.size()));
}
BENCHMARK(digit_table);

// --- Change the interface, not the function -------------------------------------------------

// A router receives the id of a device as text and forwards the message to a queue named
// after it. The first design parses the id at the edge and hands a number to everybody.
[[gnu::noinline]] std::uint32_t parse_id(std::string_view text)
{
  std::uint32_t id = 0;
  std::from_chars(text.data(), text.data() + text.size(), id);
  return id;
}

[[gnu::noinline]] std::string queue_name(std::uint32_t id)
{
  return "queue/" + std::to_string(id);
}

[[gnu::noinline]] std::string queue_name(std::string_view id)
{
  std::string name;
  name.reserve(6 + id.size());
  name += "queue/";
  name += id;
  return name;
}

void route_by_number(benchmark::State& state)
{
  std::string text = "1048576";
  for (auto _ : state) {
    benchmark::DoNotOptimize(text.data());
    benchmark::DoNotOptimize(queue_name(parse_id(text)));
  }
}
BENCHMARK(route_by_number);

void route_by_text(benchmark::State& state)
{
  std::string text = "1048576";
  for (auto _ : state) {
    benchmark::DoNotOptimize(text.data());
    benchmark::DoNotOptimize(queue_name(std::string_view(text)));
  }
}
BENCHMARK(route_by_text);

// --- What a time stamp costs ----------------------------------------------------------------

void clock_steady(benchmark::State& state)
{
  for (auto _ : state) benchmark::DoNotOptimize(std::chrono::steady_clock::now());
}
BENCHMARK(clock_steady);

void clock_tsc(benchmark::State& state)
{
  for (auto _ : state) benchmark::DoNotOptimize(ticks());
}
BENCHMARK(clock_tsc);

}  // namespace
