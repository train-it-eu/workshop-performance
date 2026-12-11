// Exercise: Virtual dispatch, four ways
//
// A renderer adds up the area of every shape in a scene. The scene is the textbook design:
// a base class with a virtual area(), and a vector of pointers to the objects.
//
// total_area() spends most of its time on something other than computing areas.
// Make it at least five times faster. More than one design gets there: try two, and
// explain where the time went in each.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

namespace {

constexpr std::size_t count = 8192;

// --- the classic hierarchy ---------------------------------------------------------------

struct shape {
  virtual ~shape() = default;
  [[nodiscard]] virtual double area() const = 0;
  [[nodiscard]] virtual int kind() const = 0;
};

struct circle final : shape {
  double radius;
  explicit circle(double r) : radius(r) {}
  [[nodiscard]] double area() const override { return std::numbers::pi * radius * radius; }
  [[nodiscard]] int kind() const override { return 0; }
};

struct square final : shape {
  double side;
  explicit square(double s) : side(s) {}
  [[nodiscard]] double area() const override { return side * side; }
  [[nodiscard]] int kind() const override { return 1; }
};

struct rectangle final : shape {
  double width, height;
  rectangle(double w, double h) : width(w), height(h) {}
  [[nodiscard]] double area() const override { return width * height; }
  [[nodiscard]] int kind() const override { return 2; }
};

struct triangle final : shape {
  double base, height;
  triangle(double b, double h) : base(b), height(h) {}
  [[nodiscard]] double area() const override { return 0.5 * base * height; }
  [[nodiscard]] int kind() const override { return 3; }
};

// --- the input: shapes of four kinds, in the order a scene file lists them ---------------

struct description {
  int kind;
  double a, b;
};

std::vector<description> make_descriptions()
{
  std::vector<description> result(count);
  std::mt19937 gen(42);
  std::uniform_int_distribution<int> kind(0, 3);
  std::uniform_real_distribution<double> size(0.5, 2.0);
  for (auto& d : result) d = {kind(gen), size(gen), size(gen)};
  return result;
}

std::vector<std::unique_ptr<shape>> make_objects(const std::vector<description>& descriptions)
{
  std::vector<std::unique_ptr<shape>> result;
  result.reserve(descriptions.size());
  for (const auto& d : descriptions) {
    switch (d.kind) {
      case 0: result.push_back(std::make_unique<circle>(d.a)); break;
      case 1: result.push_back(std::make_unique<square>(d.a)); break;
      case 2: result.push_back(std::make_unique<rectangle>(d.a, d.b)); break;
      default: result.push_back(std::make_unique<triangle>(d.a, d.b)); break;
    }
  }
  return result;
}

// --- the algorithm -----------------------------------------------------------------------

[[gnu::noinline]] double total_area(const std::vector<std::unique_ptr<shape>>& shapes)
{
  double total = 0.0;
  for (const auto& s : shapes) total += s->area();
  return total;
}

// --- the measurement ---------------------------------------------------------------------

void virtual_random_order(benchmark::State& state)
{
  const auto shapes = make_objects(make_descriptions());
  for (auto _ : state) {
    auto total = total_area(shapes);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(virtual_random_order);

}  // namespace
