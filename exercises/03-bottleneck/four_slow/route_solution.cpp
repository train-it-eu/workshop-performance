#include "programs.h"
#include <numeric>
#include <random>
#include <vector>

namespace {

struct hop {
  const hop* next;
  std::uint64_t load;
  char name[48];
};

std::vector<hop> make_route(std::span<const record> records)
{
  std::vector<std::size_t> order(records.size());
  std::iota(order.begin(), order.end(), 0);
  std::mt19937_64 gen{7};
  for (std::size_t i = order.size() - 1; i > 0; --i) {
    std::swap(order[i], order[std::uniform_int_distribution<std::size_t>{0, i - 1}(gen)]);
  }
  std::vector<hop> hops(records.size());
  for (std::size_t i = 0; i < hops.size(); ++i) hops[i] = {.next = &hops[order[i]], .load = records[i].value, .name = "hop"};
  return hops;
}

// Solution: the loop was limited by memory. Every hop was a cache miss, and the address of the
// next hop was not known until that miss had been served.
// The same route, with the hops stored in the order of travel: the next hop is the next element,
// which the hardware prefetcher has already fetched.
std::vector<hop> in_travel_order(const std::vector<hop>& hops)
{
  std::vector<hop> ordered(hops.size());
  const hop* at = hops.data();
  for (std::size_t i = 0; i < ordered.size(); ++i) {
    ordered[i] = *at;
    ordered[i].next = &ordered[(i + 1) % ordered.size()];
    at = at->next;
  }
  return ordered;
}

}  // namespace

std::uint64_t route(std::span<const record> records, int passes)
{
  const std::vector<hop> hops = in_travel_order(make_route(records));
  std::uint64_t total = 0;
  const hop* at = hops.data();
  for (int pass = 0; pass < passes; ++pass) {
    for (std::size_t i = 0; i < hops.size(); ++i) {
      total += at->load;
      at = at->next;
    }
  }
  return total;
}
