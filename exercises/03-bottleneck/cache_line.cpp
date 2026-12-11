// Memory arrives a cache line at a time: after the first byte of a line, the other 63 are free.
//
// A frame is exactly one cache line. The frames are visited in a random order, far apart in a
// 512 MiB buffer, so every visit is a cache miss. A visit reads 1, 2, 4 or all 8 words of the frame.

#include "ring.h"
#include <benchmark/benchmark.h>
#include <array>
#include <cstdint>
#include <numeric>
#include <random>
#include <vector>

struct alignas(64) frame {
  std::uint64_t next;                   // index of the next frame to visit
  std::array<std::uint64_t, 7> words;   // the rest of the cache line
};

using frames_t = std::vector<frame, huge_page_allocator<frame>>;

frames_t make_frames(std::size_t count)
{
  std::vector<std::uint64_t> order(count);
  std::iota(order.begin(), order.end(), 0);
  std::mt19937_64 gen{42};
  for (std::size_t i = count - 1; i > 0; --i) {
    std::swap(order[i], order[std::uniform_int_distribution<std::size_t>{0, i - 1}(gen)]);
  }
  frames_t frames(count);
  for (std::size_t i = 0; i < count; ++i) {
    frames[i].next = order[i];
    frames[i].words.fill(i);
  }
  return frames;
}

constexpr std::size_t visits = std::size_t{1} << 20;

void words_per_visit(benchmark::State& state)
{
  static const auto frames = make_frames((std::size_t{512} << 20) / sizeof(frame));
  const auto words = static_cast<std::size_t>(state.range(0)) - 1;  // `next` is always read
  for (auto _ : state) {
    std::uint64_t at = 0, sum = 0;
    for (std::size_t i = 0; i < visits; ++i) {
      const frame& f = frames[at];
      for (std::size_t w = 0; w < words; ++w) sum += f.words[w];
      at = f.next;
    }
    benchmark::DoNotOptimize(sum);
    benchmark::DoNotOptimize(at);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(visits));
}
BENCHMARK(words_per_visit)->ArgName("words")->Arg(1)->Arg(2)->Arg(4)->Arg(8)->Unit(benchmark::kMillisecond);
