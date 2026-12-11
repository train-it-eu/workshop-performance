# The capstone after every pass of the loop. Every pass is the whole program.
function(add_telemetry_pass pass)
  set(sources parse.cpp registry.cpp aggregate.cpp activity.cpp publisher.cpp service.cpp)
  list(TRANSFORM sources PREPEND ${pass}/)
  add_library(telemetry_core_${pass} STATIC ${sources})
  target_compile_options(telemetry_core_${pass} PRIVATE ${ARGN})
  target_include_directories(telemetry_core_${pass} PUBLIC ${pass})
  target_link_libraries(telemetry_core_${pass} PUBLIC telemetry_gateway)
  add_executable(telemetry_${pass} ${pass}/main.cpp)
  target_link_libraries(telemetry_${pass} PRIVATE telemetry_core_${pass})
endfunction()

add_telemetry_pass(pass1 -O0 -g3)   # the benchmark measures what the requirement states
add_telemetry_pass(pass2)           # ch7: the hot path is built with optimization
add_telemetry_pass(pass3)           # ch4: no hidden copies
add_telemetry_pass(pass4)           # ch5: the parser does not allocate
add_telemetry_pass(pass5)           # ch5: flat containers, no strings as keys
add_telemetry_pass(pass6)           # ch6: one lock per batch, no false sharing
add_telemetry_pass(pass7)           # ch7: no aliasing in the loop that fades the activity map
add_telemetry_pass(pass8)           # ch6: no network round trip under the lock
add_telemetry_pass(pass9)           # ch4: no unpredictable branch
