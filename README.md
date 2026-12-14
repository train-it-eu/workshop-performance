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

## Demos

Every demo of the presenter notes has a name, `demo 5-hot-cold`: it builds what it needs, picks
the cores (performance cores, one hardware thread each, never cpu0) and runs.

```bash
demo                 # every demo, in the order of the slides
demo 5               # the demos of chapter 5
demo 5-hot-cold      # build, pin, run; a unique prefix is enough
demo -n 5-hot-cold   # print the command only
demo --clang ...     # the Clang build
```

In VS Code: **Terminal > Run Task > Demo**, then type a part of the slide's title. In a terminal,
Tab completes the names. The container sets both up; outside it, put the script on the PATH and
turn on completion once:

```bash
ln -s "$PWD/exercises/demo" ~/.local/bin/demo
echo 'eval "$(demo --completion)"' >> ~/.bashrc
```

A demo is shortened to finish in seconds (a smaller size, fewer repetitions, `--quick`), so its
numbers may differ from the slide's: the slides come from the full measurement of
`exercises/measure/`, never from a demo. The demos are listed in `exercises/demos.json`. After changing them or the slides, `demo --check`
compares them with the presenter notes, and `demo --vscode` regenerates `.vscode/tasks.json`.

## Hardware counters

`perf stat` and `perf record` on hardware events need the CPU's counters, and a container gets
whatever its host kernel has:

- **native Linux**: all of them
- **WSL2 and Docker Desktop on Windows**: only if Hyper-V passes them through, which on most
  recent Intel laptops it does not. `perf` then reports `<not supported>`; software events,
  `perf record` on the CPU clock, `valgrind --tool=cachegrind` and Google Benchmark still work

Check with `perf stat -e cycles,instructions true`.
