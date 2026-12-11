// Helpers shared by the benchmarks of chapter 5.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <random>
#include <vector>

// A small, fast generator: the benchmarks must not measure the random numbers.
class fast_rng {
  std::uint64_t state_;
public:
  explicit fast_rng(std::uint64_t seed = 0x9E3779B97F4A7C15ull) : state_(seed) {}
  std::uint64_t operator()()
  {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 7;
    state_ ^= state_ << 17;
    return state_;
  }
  using result_type = std::uint64_t;
  static constexpr result_type min() { return 0; }
  static constexpr result_type max() { return ~result_type{0}; }
};

inline std::uint64_t mix(std::uint64_t x)
{
  x ^= x >> 33;
  x *= 0xFF51AFD7ED558CCDull;
  x ^= x >> 33;
  x *= 0xC4CEB9FE1A85EC53ull;
  x ^= x >> 33;
  return x;
}

// The numbers 0 .. n-1 in a random order.
inline std::vector<std::uint32_t> shuffled_indices(std::size_t n, std::uint64_t seed = 42)
{
  std::vector<std::uint32_t> v(n);
  std::iota(v.begin(), v.end(), 0u);
  fast_rng rng(seed);
  std::shuffle(v.begin(), v.end(), rng);
  return v;
}

// Makes the heap look like the heap of a program that has been running for a while.
//
// A freshly started benchmark gets its nodes from one untouched region, one after another: a
// node-based container built this way is contiguous in memory, which it never is in production.
// This allocates `2 * count` blocks of `block_bytes`, frees a random half of them in a random
// order and keeps the other half alive, so the allocations that follow land in holes spread over
// the whole region, in no particular order.
class fragmented_heap {
  std::vector<void*> kept_;
public:
  fragmented_heap(std::size_t block_bytes, std::size_t count)
  {
    std::vector<void*> blocks(2 * count);
    for (auto& b : blocks) b = std::malloc(block_bytes);
    fast_rng rng(1234);
    std::shuffle(blocks.begin(), blocks.end(), rng);
    for (std::size_t i = 0; i < count; ++i) std::free(blocks[i]);
    kept_.assign(blocks.begin() + static_cast<std::ptrdiff_t>(count), blocks.end());
  }
  fragmented_heap(const fragmented_heap&) = delete;
  fragmented_heap& operator=(const fragmented_heap&) = delete;
  ~fragmented_heap()
  {
    for (void* b : kept_) std::free(b);
  }
};
