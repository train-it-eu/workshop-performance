// A ring of nodes, one cache line each, linked in address order or in random order.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <random>
#include <sys/mman.h>
#include <vector>

struct alignas(64) node {
  std::uint64_t next;     // index of the next node of the ring
  std::uint64_t payload;  // the data a traversal reads
};

// Memory on 2 MiB boundaries, with huge pages requested (Linux), so that the measurements of this
// chapter show the caches and not the TLB. `pages.cpp` measures what the TLB costs.
template<typename T>
struct huge_page_allocator {
  using value_type = T;

  huge_page_allocator() = default;
  template<typename U>
  huge_page_allocator(const huge_page_allocator<U>&) {}

  T* allocate(std::size_t count)
  {
    constexpr std::size_t huge_page = std::size_t{2} << 20;
    const std::size_t bytes = (count * sizeof(T) + huge_page - 1) / huge_page * huge_page;
    void* memory = std::aligned_alloc(huge_page, bytes);
    ::madvise(memory, bytes, MADV_HUGEPAGE);  // advice only: without huge pages it still works
    return static_cast<T*>(memory);
  }
  void deallocate(T* memory, std::size_t) { std::free(memory); }

  bool operator==(const huge_page_allocator&) const = default;
};

using ring_nodes = std::vector<node, huge_page_allocator<node>>;

// Every node points at its neighbour in memory: 0 -> 1 -> 2 -> ... -> 0.
inline ring_nodes sequential_ring(std::size_t count)
{
  ring_nodes ring(count);
  for (std::size_t i = 0; i < count; ++i) ring[i] = {.next = (i + 1) % count, .payload = i};
  return ring;
}

// One cycle through all the nodes in a random order (Sattolo's algorithm).
inline ring_nodes random_ring(std::size_t count)
{
  std::vector<std::uint64_t> order(count);
  std::iota(order.begin(), order.end(), 0);
  std::mt19937_64 gen{42};
  for (std::size_t i = count - 1; i > 0; --i) {
    std::swap(order[i], order[std::uniform_int_distribution<std::size_t>{0, i - 1}(gen)]);
  }
  ring_nodes ring(count);
  for (std::size_t i = 0; i < count; ++i) ring[i] = {.next = order[i], .payload = i};
  return ring;
}

inline std::size_t nodes_in(std::size_t kibibytes) { return kibibytes * 1024 / sizeof(node); }
