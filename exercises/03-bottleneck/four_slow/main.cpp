// Exercise: Four slow programs
//
// fingerprint, alarms, route and journal each take about a second, for four different reasons.
// For each of them find out what it is waiting for, and prove it: change one thing, in the way it
// is run or in its code, that makes it clearly faster.
//
//   four_slow <fingerprint|alarms|route|journal> [--items N] [--sorted]
//
//   --items N   process N records instead of 1 000 000 (the total amount of work stays the same)
//   --sorted    sort the records by value before processing them

#include "programs.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <print>
#include <random>
#include <string_view>
#include <vector>

namespace {

struct program {
  std::string_view name;
  std::uint64_t (*run)(std::span<const record>, int);
  std::uint64_t work;  // records to process in total: tuned so that every program takes about a second
};

constexpr program programs[] = {
  {"fingerprint", fingerprint, 850'000'000},
  {"alarms", alarms, 200'000'000},
  {"route", route, 4'000'000},
  {"journal", journal, 9'000'000},
};

std::vector<record> make_records(std::size_t count, bool sorted)
{
  std::vector<record> records(count);
  std::mt19937 gen{42};
  std::uniform_int_distribution<int> channel{0, 15}, value{0, 999};
  std::uint32_t id = 0;
  for (record& r : records) {
    r = {.id = id++,
         .channel = static_cast<std::uint16_t>(channel(gen)),
         .value = static_cast<std::uint16_t>(value(gen))};
  }
  if (sorted) std::ranges::sort(records, {}, &record::value);
  return records;
}

int usage()
{
  std::println(stderr, "usage: four_slow <fingerprint|alarms|route|journal> [--items N] [--sorted]");
  return EXIT_FAILURE;
}

}  // namespace

int main(int argc, char* argv[])
{
  if (argc < 2) return usage();
  const auto selected = std::ranges::find(programs, std::string_view{argv[1]}, &program::name);
  if (selected == std::end(programs)) return usage();

  std::size_t items = 1'000'000;
  bool sorted = false;
  for (int i = 2; i < argc; ++i) {
    const std::string_view arg{argv[i]};
    if (arg == "--sorted")
      sorted = true;
    else if (arg == "--items" && i + 1 < argc)
      items = std::strtoull(argv[++i], nullptr, 10);
    else
      return usage();
  }
  if (items == 0) return usage();

  const auto records = make_records(items, sorted);
  const int passes = static_cast<int>(std::max<std::uint64_t>(1, selected->work / items));

  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t result = selected->run(records, passes);
  const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

  const double processed = static_cast<double>(items) * passes;
  std::println("{}: {:.2f} s, {} records x {} passes, {:.2f} ns per record (result {:#x})", selected->name,
               elapsed.count(), items, passes, elapsed.count() * 1e9 / processed, result);
}
