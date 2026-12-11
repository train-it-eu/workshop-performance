add_benchmark(lying_benchmark lying_benchmark.cpp)
add_benchmark(lying_benchmark_solution lying_benchmark_solution.cpp)

add_executable(mystery_slow
  mystery_slow/main.cpp mystery_slow/generate.cpp mystery_slow/parse.cpp
  mystery_slow/filter.cpp mystery_slow/statistics.cpp mystery_slow/report.cpp)

add_executable(mystery_slow_solution
  mystery_slow/main.cpp mystery_slow/generate.cpp mystery_slow/parse.cpp
  mystery_slow/filter_solution.cpp mystery_slow/statistics.cpp mystery_slow/report.cpp)

add_executable(mystery_slow_timed
  mystery_slow/main_timed.cpp mystery_slow/generate.cpp mystery_slow/parse.cpp
  mystery_slow/filter.cpp mystery_slow/statistics.cpp mystery_slow/report.cpp)

add_executable(clock_cost clock_cost.cpp)
add_executable(clock_cost_solution clock_cost_solution.cpp)
add_benchmark(elision elision.cpp)
add_benchmark(stream_or_single stream_or_single.cpp)
add_benchmark(predictor_sweep predictor_sweep.cpp)
add_benchmark(predictor_sweep_solution predictor_sweep_solution.cpp)
add_benchmark(heap_state heap_state.cpp)
add_executable(first_call first_call.cpp)
add_benchmark(benchmark_tour benchmark_tour.cpp)
add_executable(slow_replies slow_replies.cpp)
add_executable(slow_replies_solution slow_replies_solution.cpp)
add_executable(timing_samples timing_samples.cpp)
add_executable(coordinated_omission coordinated_omission.cpp)
