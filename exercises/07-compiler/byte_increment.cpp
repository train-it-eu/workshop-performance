// Exercise: The slow byte
//
// brighten() adds a constant to every pixel of an 8-bit grayscale image. The same
// function was instantiated for five one-byte pixel types, and one of them is several
// times faster than the other four.
//
// Find out from the generated code why, and make all five equally fast without changing
// the pixel types and without changing what brighten() does.

#include <benchmark/benchmark.h>
#include <cstddef>
#include <cstdint>
#include <vector>

// Out of line, as a library function called from another translation unit would be.
template<typename Pixel>
[[gnu::noinline]] void brighten(std::vector<Pixel>& image, int delta)
{
  for (std::size_t i = 0; i < image.size(); ++i)
    image[i] = static_cast<Pixel>(static_cast<int>(image[i]) + delta);
}

template<typename Pixel>
void brighten_image(benchmark::State& state)
{
  std::vector<Pixel> image(static_cast<std::size_t>(state.range(0)), Pixel{100});
  int delta = 1;
  for (auto _ : state) {
    benchmark::DoNotOptimize(delta);
    brighten(image, delta);
    benchmark::DoNotOptimize(image.data());
  }
}
BENCHMARK(brighten_image<char>)->Arg(64 * 64);
BENCHMARK(brighten_image<signed char>)->Arg(64 * 64);
BENCHMARK(brighten_image<unsigned char>)->Arg(64 * 64);
BENCHMARK(brighten_image<std::byte>)->Arg(64 * 64);
BENCHMARK(brighten_image<char8_t>)->Arg(64 * 64);
