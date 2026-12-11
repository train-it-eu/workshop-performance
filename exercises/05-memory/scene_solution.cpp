// Exercise: Only the visible ones
//
// A renderer keeps the nodes of a scene in one vector. Before drawing a frame it counts the
// visible nodes of every layer, and that pass over 2 million nodes takes far longer than the
// amount of data it needs would suggest.
//
// Make count_visible() faster. The public interface of `scene` must stay as it is: the rest
// of the renderer (not shown) uses add(), size() and transform_of().
// Measure before and after, and explain the factor you got.
//
// Solution

#include "common.h"
#include <benchmark/benchmark.h>
#include <array>
#include <cstdint>
#include <vector>

using matrix4 = std::array<float, 16>;

class scene {
  // One array per group of members that are used together: the pass over the layers reads
  // 2 bytes per node instead of pulling 88 bytes through the cache.
  struct geometry {
    matrix4 transform;
    std::array<float, 4> bounding_sphere;
    std::uint32_t material;
  };
  std::vector<geometry> geometry_;
  std::vector<std::uint8_t> layer_;
  std::vector<std::uint8_t> visible_;   // not vector<bool>: one byte each, plain loads
public:
  void add(const matrix4& transform, std::uint8_t layer, bool visible)
  {
    geometry_.push_back({.transform = transform, .bounding_sphere = {}, .material = 0});
    layer_.push_back(layer);
    visible_.push_back(visible);
  }

  [[nodiscard]] std::size_t size() const { return geometry_.size(); }
  [[nodiscard]] const matrix4& transform_of(std::size_t i) const { return geometry_[i].transform; }

  [[nodiscard]] std::size_t count_visible(std::uint8_t layer) const
  {
    std::size_t n = 0;
    for (std::size_t i = 0; i < layer_.size(); ++i) n += visible_[i] & (layer_[i] == layer);
    return n;
  }
};

void visible_nodes(benchmark::State& state)
{
  scene s;
  fast_rng rng;
  for (int i = 0; i < 2'000'000; ++i)
    s.add(matrix4{}, static_cast<std::uint8_t>(rng() % 8), rng() % 4 != 0);
  for (auto _ : state) {
    benchmark::DoNotOptimize(&s);
    benchmark::DoNotOptimize(s.count_visible(3));
  }
}
BENCHMARK(visible_nodes)->Unit(benchmark::kMicrosecond);
