// Exercise: Virtual dispatch, four ways
//
// A renderer adds up the area of every shape in a scene. The scene is the textbook design:
// a base class with a virtual area(), and a vector of pointers to the objects.
//
// total_area() spends most of its time on something other than computing areas.
// Make it at least five times faster. More than one design gets there: try two, and
// explain where the time went in each.
//
// Solution: the same shapes dispatched five ways. The numbers on the slides of the
// "Function calls and polymorphism" section come from this file.

#include <benchmark/benchmark.h>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <numbers>
#include <random>
#include <variant>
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

// --- the same shapes with no base class --------------------------------------------------

struct circle_v {
  double radius;
  [[nodiscard]] double area() const { return std::numbers::pi * radius * radius; }
};
struct square_v {
  double side;
  [[nodiscard]] double area() const { return side * side; }
};
struct rectangle_v {
  double width, height;
  [[nodiscard]] double area() const { return width * height; }
};
struct triangle_v {
  double base, height;
  [[nodiscard]] double area() const { return 0.5 * base * height; }
};

using any_shape = std::variant<circle_v, square_v, rectangle_v, triangle_v>;

struct shapes_by_type {
  std::vector<circle_v> circles;
  std::vector<square_v> squares;
  std::vector<rectangle_v> rectangles;
  std::vector<triangle_v> triangles;
};

// --- the input: the same sequence of kinds and sizes for every representation ------------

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

std::vector<any_shape> make_variants(const std::vector<description>& descriptions)
{
  std::vector<any_shape> result;
  result.reserve(descriptions.size());
  for (const auto& d : descriptions) {
    switch (d.kind) {
      case 0: result.emplace_back(circle_v{d.a}); break;
      case 1: result.emplace_back(square_v{d.a}); break;
      case 2: result.emplace_back(rectangle_v{d.a, d.b}); break;
      default: result.emplace_back(triangle_v{d.a, d.b}); break;
    }
  }
  return result;
}

shapes_by_type make_by_type(const std::vector<description>& descriptions)
{
  shapes_by_type result;
  for (const auto& d : descriptions) {
    switch (d.kind) {
      case 0: result.circles.push_back({d.a}); break;
      case 1: result.squares.push_back({d.a}); break;
      case 2: result.rectangles.push_back({d.a, d.b}); break;
      default: result.triangles.push_back({d.a, d.b}); break;
    }
  }
  return result;
}

// --- the algorithm, once per representation ----------------------------------------------

[[gnu::noinline]] double total_area(const std::vector<std::unique_ptr<shape>>& shapes)
{
  double total = 0.0;
  for (const auto& s : shapes) total += s->area();
  return total;
}

[[gnu::noinline]] double total_area(const std::vector<any_shape>& shapes)
{
  double total = 0.0;
  for (const auto& s : shapes) total += std::visit([](const auto& x) { return x.area(); }, s);
  return total;
}

template<typename Shape>
double total_area(const std::vector<Shape>& shapes)
{
  double total = 0.0;
  for (const auto& s : shapes) total += s.area();
  return total;
}

[[gnu::noinline]] double total_area(const shapes_by_type& shapes)
{
  return total_area(shapes.circles) + total_area(shapes.squares) + total_area(shapes.rectangles) +
         total_area(shapes.triangles);
}

// --- the measurements --------------------------------------------------------------------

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

// The same objects at the same addresses: only the order of the pointers changes.
void virtual_sorted_by_type(benchmark::State& state)
{
  auto shapes = make_objects(make_descriptions());
  std::ranges::stable_sort(shapes, {}, [](const auto& s) { return s->kind(); });
  for (auto _ : state) {
    auto total = total_area(shapes);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(virtual_sorted_by_type);

// Sorted before the objects are created: same order of types, and the objects are adjacent in memory.
void virtual_created_by_type(benchmark::State& state)
{
  auto descriptions = make_descriptions();
  std::ranges::stable_sort(descriptions, {}, &description::kind);
  const auto shapes = make_objects(descriptions);
  for (auto _ : state) {
    auto total = total_area(shapes);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(virtual_created_by_type);

void variant_random_order(benchmark::State& state)
{
  const auto shapes = make_variants(make_descriptions());
  for (auto _ : state) {
    auto total = total_area(shapes);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(variant_random_order);

void variant_sorted_by_type(benchmark::State& state)
{
  auto shapes = make_variants(make_descriptions());
  std::ranges::stable_sort(shapes, {}, [](const auto& s) { return s.index(); });
  for (auto _ : state) {
    auto total = total_area(shapes);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(variant_sorted_by_type);

void one_vector_per_type(benchmark::State& state)
{
  const auto shapes = make_by_type(make_descriptions());
  for (auto _ : state) {
    auto total = total_area(shapes);
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * count);
}
BENCHMARK(one_vector_per_type);

}  // namespace
