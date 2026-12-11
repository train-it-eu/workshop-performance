# The capstone: a telemetry service that misses its latency requirement.

# The world around the service: the gateway that produces the input and the collector that
# receives the snapshots. Not part of the service, and not part of the exercise.
add_library(telemetry_gateway STATIC generate.cpp collector.cpp)
target_link_libraries(telemetry_gateway PUBLIC Threads::Threads)
target_include_directories(telemetry_gateway PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_library(telemetry_core STATIC parse.cpp registry.cpp aggregate.cpp activity.cpp publisher.cpp
                                  service.cpp)
target_compile_options(telemetry_core PRIVATE -O0 -g3)
target_link_libraries(telemetry_core PUBLIC telemetry_gateway)

add_executable(telemetry main.cpp)
target_link_libraries(telemetry PRIVATE telemetry_core)

add_subdirectory(solution)
