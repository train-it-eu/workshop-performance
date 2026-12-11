add_benchmark(byte_increment byte_increment.cpp)
add_benchmark(byte_increment_solution byte_increment_solution.cpp)

add_benchmark(aliasing aliasing.cpp)

# Functions to read the generated code of; nothing to run.
add_library(codegen_examples OBJECT optimizer_map.cpp ub_examples.cpp)

add_benchmark(undefined_behavior undefined_behavior.cpp)
target_compile_options(undefined_behavior PRIVATE -O3)

add_benchmark(assumptions assumptions.cpp)
add_benchmark(assumptions_solution assumptions_solution.cpp)

# The same floating-point kernels under two sets of rules.
add_library(fp_kernels_strict OBJECT fp_kernels.cpp)
target_compile_definitions(fp_kernels_strict PRIVATE FP_VARIANT=strict)
target_compile_options(fp_kernels_strict PRIVATE -O3)
add_library(fp_kernels_relaxed OBJECT fp_kernels.cpp)
target_compile_definitions(fp_kernels_relaxed PRIVATE FP_VARIANT=relaxed)
target_compile_options(fp_kernels_relaxed PRIVATE -O3 -fno-math-errno -fno-trapping-math
                                                  -fno-signed-zeros -fassociative-math)

add_benchmark(vectorize_reasons vectorize.cpp calibration.cpp
              $<TARGET_OBJECTS:fp_kernels_strict> $<TARGET_OBJECTS:fp_kernels_relaxed>)
target_compile_options(vectorize_reasons PRIVATE -O3 -fopenmp-simd)

# The same kernels once per optimization level and instruction set.
function(add_flag_kernels variant)
  add_library(flag_kernels_${variant} OBJECT flag_kernels.cpp)
  target_compile_definitions(flag_kernels_${variant} PRIVATE FLAGS_VARIANT=${variant})
  target_compile_options(flag_kernels_${variant} PRIVATE ${ARGN})
  target_sources(opt_levels PRIVATE $<TARGET_OBJECTS:flag_kernels_${variant}>)
endfunction()

add_benchmark(opt_levels opt_levels.cpp)
add_flag_kernels(O0 -O0)
add_flag_kernels(Og -Og)
add_flag_kernels(O1 -O1)
add_flag_kernels(O2 -O2)
add_flag_kernels(O3 -O3)
add_flag_kernels(Os -Os)
add_flag_kernels(O2_avx2 -O2 -march=x86-64-v3)
add_flag_kernels(O3_avx2 -O3 -march=x86-64-v3)
add_flag_kernels(O3_native -O3 -march=native)

# One decoder per set of hardening flags. Ubuntu's gcc turns several of them on by
# default, so the baseline switches everything off explicitly.
set(hardening_off -fno-stack-protector -U_FORTIFY_SOURCE -fcf-protection=none
                  -fno-stack-clash-protection)
function(add_hardening_variant variant)
  add_benchmark(hardening_${variant} hardening.cpp)
  target_compile_options(hardening_${variant} PRIVATE ${hardening_off} ${ARGN})
endfunction()

add_hardening_variant(none)
add_hardening_variant(stack_protector -fstack-protector-strong)
add_hardening_variant(fortify -D_FORTIFY_SOURCE=3)
add_hardening_variant(cf_protection -fcf-protection=full)
add_hardening_variant(auto_init -ftrivial-auto-var-init=zero)
add_hardening_variant(assertions -D_GLIBCXX_ASSERTIONS)
add_hardening_variant(ubsan -fsanitize=undefined)
target_link_options(hardening_ubsan PRIVATE -fsanitize=undefined)
add_hardening_variant(asan -fsanitize=address)
target_link_options(hardening_asan PRIVATE -fsanitize=address)
# What a distribution ships by default.
add_benchmark(hardening_distro_default hardening.cpp)

add_benchmark(inlining inlining.cpp calibration.cpp)
add_benchmark(compile_time compile_time.cpp)

# Exercise: a program of seven translation units, to be made faster with build flags only.
add_executable(sensor_report
  sensor_report/main.cpp sensor_report/generate.cpp sensor_report/text.cpp
  sensor_report/parse.cpp sensor_report/limits.cpp sensor_report/validate.cpp
  sensor_report/stats.cpp)

add_benchmark(loudness loudness.cpp adc.cpp)
add_benchmark(loudness_solution loudness_solution.cpp)
# -fopenmp-simd enables #pragma omp simd, and nothing else of OpenMP.
target_compile_options(loudness PRIVATE -fopenmp-simd)
target_compile_options(loudness_solution PRIVATE -fopenmp-simd)

# The same 40 decoders with three inlining policies for the parser they share.
foreach(policy IN ITEMS heuristic always never)
  add_library(inline_size_${policy} OBJECT inline_size.cpp)
endforeach()
target_compile_definitions(inline_size_heuristic PRIVATE "INLINING=inline")
target_compile_definitions(inline_size_always PRIVATE "INLINING=[[gnu::always_inline]] inline")
target_compile_definitions(inline_size_never PRIVATE "INLINING=[[gnu::noinline]]")

# A call inside a shared library; read the generated code with and without
# -fno-semantic-interposition.
add_library(interposition OBJECT interposition.cpp)
set_target_properties(interposition PROPERTIES POSITION_INDEPENDENT_CODE ON)
