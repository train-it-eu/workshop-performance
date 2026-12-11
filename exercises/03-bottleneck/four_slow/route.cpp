#include "programs.h"
#include <numeric>
#include <random>
#include <vector>

namespace {

// A hop of the route a reading takes through the plant. Hops are linked in the order of travel.
struct hop {
  const hop* next;
  std::uint64_t load;
  char name[48];
};

// The route visits every hop once, in an order that has nothing to do with where the hops are stored.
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

}  // namespace

// The total load along the route.
std::uint64_t route(std::span<const record> records, int passes)
{
  const std::vector<hop> hops = make_route(records);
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
