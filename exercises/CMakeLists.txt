cmake_minimum_required(VERSION 3.25)
project(workshop_performance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Measure what you ship: optimized, with the symbols and the frame pointers a profiler needs.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
add_compile_options(-Wall -Wextra -fno-omit-frame-pointer)

find_package(benchmark REQUIRED)

function(add_benchmark name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE benchmark::benchmark_main)
endfunction()

find_package(Threads REQUIRED)

# One directory per chapter of the course; each owns its CMakeLists.txt.
foreach(chapter IN ITEMS 01-mindset 02-measurement 03-bottleneck 04-cpu 05-memory 06-concurrency 07-compiler 08-tuning)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${chapter}/CMakeLists.txt")
    add_subdirectory(${chapter})
  endif()
endforeach()
