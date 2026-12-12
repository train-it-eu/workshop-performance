# The measurements behind the slides of the chapter: one file per section.
add_benchmark(demo_copies demo_copies.cpp)
add_benchmark(demo_branches demo_branches.cpp)
# gcc's identical code folding (-fipa-icf, on at -O2) ignores [[likely]]/[[unlikely]] and merges
# checksum_likely with checksum_unlikely, so both rows would time one function (GCC bug 106716)
target_compile_options(demo_branches PRIVATE $<$<CXX_COMPILER_ID:GNU>:-fno-ipa-icf>)

add_benchmark(demo_chains demo_chains.cpp reduce_strict.cpp reduce_fast_math.cpp)
# Both at -O3, so that the only difference is the permission to reorder floating-point additions.
set_source_files_properties(reduce_strict.cpp PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(reduce_fast_math.cpp PROPERTIES
  COMPILE_OPTIONS "-O3;-fassociative-math;-fno-signed-zeros;-fno-trapping-math")
add_benchmark(demo_virtual_call demo_virtual_call.cpp)
add_benchmark(demo_callables demo_callables.cpp)
add_benchmark(demo_cheap_expensive demo_cheap_expensive.cpp)
add_benchmark(demo_front_end demo_front_end.cpp)

# Exercise: the cost of reporting a failure
add_benchmark(error_reporting error_reporting.cpp)
add_benchmark(error_reporting_solution error_reporting_solution.cpp)
add_executable(throw_latency throw_latency.cpp)

# -O3: gcc vectorizes only the simplest loops at -O2 (chapter 7).
add_benchmark(demo_simd demo_simd.cpp)
target_compile_options(demo_simd PRIVATE -O3)
add_benchmark(demo_simd_avx2 demo_simd.cpp)
target_compile_options(demo_simd_avx2 PRIVATE -O3 -march=x86-64-v3)


# Exercise: remove the hidden copies
add_benchmark(hidden_copies hidden_copies.cpp)
add_benchmark(hidden_copies_solution hidden_copies_solution.cpp)

# Exercise: a filter the branch predictor cannot learn
add_benchmark(branchy_filter branchy_filter.cpp)
add_benchmark(branchy_filter_solution branchy_filter_solution.cpp)

# Exercise: break the dependency chain
add_benchmark(dependency_chain dependency_chain.cpp)
add_benchmark(dependency_chain_solution dependency_chain_solution.cpp)

# Exercise: virtual dispatch, four ways
add_benchmark(dispatch dispatch.cpp)
add_benchmark(dispatch_solution dispatch_solution.cpp)
