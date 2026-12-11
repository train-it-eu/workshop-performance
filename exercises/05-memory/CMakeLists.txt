# Chapter 5: Optimizing memory and IO

# the measurements behind the slides
add_benchmark(layout layout.cpp)
add_benchmark(containers containers.cpp)
add_benchmark(search search.cpp)
add_benchmark(order_book order_book.cpp)
add_benchmark(access access.cpp)
add_benchmark(page_cost pages.cpp)
add_executable(cache_warming cache_warming.cpp)
add_executable(malloc_latency malloc_latency.cpp)
add_executable(algorithms_allocate algorithms_allocate.cpp)
add_executable(cross_thread_free cross_thread_free.cpp)
target_link_libraries(cross_thread_free PRIVATE Threads::Threads)
add_benchmark(alloc alloc.cpp)
add_benchmark(io io.cpp)

# the exercises: a starter and its solution
add_benchmark(readings readings.cpp)
add_benchmark(readings_solution readings_solution.cpp)
add_benchmark(scene scene.cpp)
add_benchmark(scene_solution scene_solution.cpp)
add_benchmark(sessions sessions.cpp)
add_benchmark(sessions_solution sessions_solution.cpp)
add_benchmark(telemetry_lines telemetry_lines.cpp)
add_benchmark(telemetry_lines_solution telemetry_lines_solution.cpp)
add_benchmark(event_log event_log.cpp)
add_benchmark(event_log_solution event_log_solution.cpp)
