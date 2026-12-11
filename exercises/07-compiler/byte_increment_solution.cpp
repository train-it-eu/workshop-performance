// Exercise: The slow byte
// Solution
//
// A one-byte write through char, signed char, unsigned char or std::byte may modify any
// object, including the vector's own begin and end pointers, so image.size() was reloaded
// from memory on every iteration and the loop was not vectorized. A range-for loop reads
// begin and end once into local variables, which nothing can alias.

#include <benchmark/benchmark.h>
#include <cstddef>
#include <cstdint>
#include <vector>

// Out of line, as a library function called from another translation unit would be.
template<typename Pixel>
[[gnu::noinline]] void brighten(std::vector<Pixel>& image, int delta)
{
  for (Pixel& pixel : image) pixel = static_cast<Pixel>(static_cast<int>(pixel) + delta);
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
