add_benchmark(ilp ilp.cpp)
add_benchmark(accumulators accumulators.cpp)
add_benchmark(accumulators_solution accumulators_solution.cpp)
add_benchmark(branches branches.cpp)
add_benchmark(staircase staircase.cpp)
add_benchmark(lanes lanes.cpp)
add_benchmark(cache_line cache_line.cpp)
add_benchmark(pages pages.cpp)

add_executable(four_slow
  four_slow/main.cpp four_slow/fingerprint.cpp four_slow/alarms.cpp four_slow/route.cpp four_slow/journal.cpp)

add_executable(four_slow_solution
  four_slow/main.cpp four_slow/fingerprint_solution.cpp four_slow/alarms_solution.cpp
  four_slow/route_solution.cpp four_slow/journal_solution.cpp)
add_benchmark(cache_sizes cache_sizes.cpp)
add_benchmark(cache_sizes_solution cache_sizes_solution.cpp)
