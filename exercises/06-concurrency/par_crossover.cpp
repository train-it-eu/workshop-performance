// When is a parallel loop worth starting? The same loop, sequential and on four threads.
//   taskset -c 6-9 ./par_crossover
// The last column is std::transform(std::execution::par, ...). libstdc++ runs it in parallel only
// when Intel TBB is installed (CMake links TBB::tbb when it finds it); without TBB it compiles to the
// serial backend and the column is a second sequential one. The program prints which it got.
#include "fork_join.h"

#include <algorithm>
#include <cmath>
#include <execution>
#include <print>
#include <tuple>

namespace {

// Cheap per element: the loop is limited by how fast memory delivers the data.
void scale(float* out, const float* in, std::size_t first, std::size_t last)
{
  for (std::size_t i = first; i < last; ++i) out[i] = in[i] * 0.5f + 1.0f;
}

// Expensive per element: the loop is limited by the CPU.
void tone_map(float* out, const float* in, std::size_t first, std::size_t last)
{
  for (std::size_t i = first; i < last; ++i) out[i] = std::pow(in[i], 1.0f / 2.2f);
}

template<typename Loop>
double ns_per_element(std::size_t size, Loop loop)
{
  const std::size_t calls = std::clamp<std::size_t>((std::size_t{1} << 24) / size, 1, 2000);
  return bench::best_of(7, [&] {
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < calls; ++i) loop();
    return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() /
           static_cast<double>(calls * size);
  });
}

}  // namespace

int main()
{
  const int threads = static_cast<int>(bench::allowed_cpus().size());
  constexpr std::size_t max_size = std::size_t{1} << 24;
  std::vector<float> in(max_size, 0.25f), out(max_size);
  // TBB starts its workers on the first parallel call, and a new thread inherits its creator's CPU
  // mask: started after pin_to(0), all of them shared one core (found 2026-12-14, 113% CPU in all).
  std::transform(std::execution::par, in.data(), in.data() + max_size, out.data(), [](float x) { return x; });
  bench::pin_to(0);
  ForkJoinPool pool(threads);

#if defined(_PSTL_PAR_BACKEND_TBB)
  std::println("std::execution::par: Intel TBB backend (its own thread pool, not pinned by this program)");
#else
  std::println("std::execution::par: no parallel backend, it runs sequentially");
#endif

  using Kernel = void (*)(float*, const float*, std::size_t, std::size_t);
  using Element = float (*)(float);
  const std::tuple<const char*, Kernel, Element> kernels[] = {
    {"scale (cheap)", scale, [](float x) { return x * 0.5f + 1.0f; }},
    {"tone_map (expensive)", tone_map, [](float x) { return std::pow(x, 1.0f / 2.2f); }}};
  for (const auto& [name, kernel, element] : kernels) {
    std::println("{}: ns per element, {} threads", name, threads);
    std::println("{:>10} | {:>10} | {:>12} | {:>12} | {:>12}", "elements", "sequential", "new threads", "thread pool",
                 "std par");
    for (std::size_t size = 1 << 8; size <= max_size; size <<= 2) {
      const auto body = [&](std::size_t first, std::size_t last) { kernel(out.data(), in.data(), first, last); };
      std::println("{:10} | {:10.3f} | {:12.3f} | {:12.3f} | {:12.3f}", size,
                   ns_per_element(size, [&] { body(0, size); }),
                   ns_per_element(size, [&] { parallel_for_spawn(size, threads, body); }),
                   ns_per_element(size, [&] { pool.parallel_for(size, body); }), ns_per_element(size, [&] {
                     std::transform(std::execution::par, in.data(), in.data() + size, out.data(), element);
                   }));
    }
  }
}
