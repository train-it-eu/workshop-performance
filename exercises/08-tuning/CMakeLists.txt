# How quiet is this core?
add_executable(jitter jitter.cpp)
add_executable(jitter_solution jitter_solution.cpp)

# A gate that fails only on a real regression
add_executable(perf_gate gate/perf_gate.cpp)
add_executable(perf_gate_solution gate/perf_gate_solution.cpp)
add_benchmark(gain_benchmark gate/gain_benchmark.cpp)
add_executable(gain_instructions gate/gain_instructions.cpp)

# Measurements behind the slides
add_executable(rng_latency rng_latency.cpp)
add_executable(warm_up warm_up.cpp)
add_executable(fade_cost fade_cost.cpp)
add_executable(wakeup_latency wakeup_latency.cpp)
target_link_libraries(wakeup_latency PRIVATE Threads::Threads)
add_benchmark(tradeoffs tradeoffs.cpp)

add_subdirectory(capstone)
