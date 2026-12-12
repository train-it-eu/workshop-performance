# workshop-performance

Exercises of the *High-Performance and Low-Latency C++* workshop.

## Getting started

Open this folder in VS Code and accept **Reopen in Container**. The container
(`trainiteu/cpp-performance`) brings GCC 16, Clang 23, Conan, `perf`, valgrind, heaptrack and the
FlameGraph scripts, and Google Benchmark prebuilt for both compilers. Pull it before the workshop,
as it is a few GB:

```bash
docker pull trainiteu/cpp-performance
```

Then build with CMake Tools, or:

```bash
cd exercises
cmake --preset conan-gcc-16-23
cmake --build --preset conan-gcc-16-23-relwithdebinfo
```

## Hardware counters

`perf stat` and `perf record` on hardware events need the CPU's counters, and a container gets
whatever its host kernel has:

- **native Linux**: all of them
- **WSL2 and Docker Desktop on Windows**: only if Hyper-V passes them through, which on most
  recent Intel laptops it does not. `perf` then reports `<not supported>`; software events,
  `perf record` on the CPU clock, `valgrind --tool=cachegrind` and Google Benchmark still work

Check with `perf stat -e cycles,instructions true`.
