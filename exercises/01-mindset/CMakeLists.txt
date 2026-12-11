add_benchmark(guess_then_measure guess_then_measure.cpp)

add_executable(deadline deadline.cpp)
add_executable(deadline_solution deadline_solution.cpp)
add_benchmark(batching batching.cpp)
add_executable(latency_distribution latency_distribution.cpp)
add_benchmark(price_list price_list.cpp)
target_link_libraries(price_list PRIVATE Threads::Threads)
