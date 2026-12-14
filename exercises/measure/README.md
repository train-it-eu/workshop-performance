# Re-measuring the slides

Every number on the slides of *High-Performance and Low-Latency C++* that was measured has a
presenter-note line `- Measured: ...`, and every capture still to be made on a real machine has a
`TODO`. `manifest.json` turns each of them into commands, and the values the slide shows today.
This directory re-runs all of it on one machine and puts the new numbers next to the old ones.

| File | What it does |
| --- | --- |
| `manifest.json` | one entry per `- Measured:` note and per `TODO`: commands, cores, needs, the slide's values |
| `run_all.sh` | records the machine, builds with gcc and clang, runs the entries pinned |
| `runner.py` | the part of `run_all.sh` that runs the entries; writes `status.jsonl` |
| `compare.py` | slide value, new value and ratio, per chapter and slide; then what was skipped and why |
| `compare.py --worklist` | `WORKLIST.md`: what to change on which slide, and the procedure for doing it |
| `../demo --run-all` | every demo once, as the room sees it; `run_all.sh` calls it after the entries |
| `results/<host>-<date>/` | `machine.txt`, the build logs, one raw output per command, `status.jsonl`, `demos/`, `WORKLIST.md` |

## Quick start

```bash
cd exercises/measure
./run_all.sh --quick --only '^0[14]-'     # a smoke test: a few minutes
./run_all.sh                              # the full run
./compare.py results/<host>-<date>        # or: --changed, --threshold 0.1, --only '^05-', --json out.json
```

A full run ends by writing `results/<host>-<date>/WORKLIST.md`, which is what the run is for:
see [Applying a run to the slides](#applying-a-run-to-the-slides).

Options of `run_all.sh`:

- `--only <regex>`: entries whose id matches (ids are `<chapter>-<slide title>[-N][-todo]`)
- `--quick`: 2 repetitions, `--benchmark_min_time=0.05s`, one run of each program, the
  entry's `quick_cmd` where it has one; for testing the harness, never for the slides
- `--skip-root`: do not run what needs root (governor switching, `drop_caches`, `perf c2c`)
- `--cores "<list>"`: the cores to pin to, as for `taskset -c`. The first is used by single-core
  entries, the first N by entries that need N (at most 4, chapter 6). Default: the isolated
  cores if there are any, otherwise one hardware thread on each of the four highest-numbered
  performance cores, never cpu0 or its SMT sibling
- `--no-build`: reuse `build/gcc` and `build/clang`
- `--compilers gcc,clang`: either or both (`CXX_GCC`, `CXX_CLANG` choose the executables; the
  defaults are the newest *released* `g++-N` and `clang++-N` on the PATH: the slides are always
  measured with the newest compiler releases, and a trunk snapshot is skipped with a message)
- `--results <dir>`, `--dry-run` (print the commands, run nothing)
- `--no-demos`; `--demos <regex>` to run the matching demos also with `--only` or `--quick`
  (a full run runs all of them; demo ids are `<chapter>-<name>`, e.g. `'^5-'`)

What needs something this machine lacks is **skipped and reported, never faked**: `perf` without
hardware counters, root, `strace`, `heaptrack`, `valgrind`, the FlameGraph scripts, jemalloc,
TBB, a second NUMA node, an isolated core, Google Benchmark's `compare.py`. A need is checked
per command, so the commands of the same entry that do not use the missing tool still run.
`capabilities.json` in the results says what was found.

## The machine

Native Linux on bare metal. Not WSL2 and not an ordinary cloud VM: neither exposes hardware
performance counters, and a hypervisor takes a core away for milliseconds (the slides measured
on WSL2 say so in their notes). A rented bare-metal server works (Hetzner AX/EX, OVH bare
metal, AWS `*.metal`, Equinix Metal). The more current the numbers, the better: the newest
Ubuntu release (an interim one if it is newer than the LTS), fully updated and rebooted before
the run, with the newest compiler releases (see below).

### Packages (Ubuntu 24.04 or later)

```bash
sudo apt install build-essential cmake ninja-build python3-pip python3-scipy git \
                 g++-<newest> clang-<newest> llvm-<newest> libc++-<newest>-dev libc++abi-<newest>-dev \
                 linux-tools-$(uname -r) linux-tools-generic \
                 strace valgrind heaptrack libjemalloc2 libtbb-dev numactl \
                 linux-cpupower util-linux
pip install conan                     # Conan 2, for Google Benchmark
git clone https://github.com/brendangregg/FlameGraph ~/FlameGraph       # or set FLAMEGRAPH_DIR
git clone https://github.com/google/benchmark ~/gbench && pip install -r ~/gbench/tools/requirements.txt
export GBENCH_COMPARE=~/gbench/tools/compare.py
```

The slides are measured with the newest released GCC and Clang, never a trunk snapshot. Check
what the distribution ships: Ubuntu 26.04's `g++-16` is a snapshot ("16.0.1 20260322
(experimental)"), and so is the PPA's. A GCC release missing from the packages is built from
the release tarball (`--program-suffix=-<major>`, its `bin` first on the PATH); Clang releases
come from `apt.llvm.org`. The harness
picks the highest-numbered `g++-N` and `clang++-N` it finds, so install the newest before a run;
`CXX_GCC`/`CXX_CLANG` override it, and `machine.txt` records what was used.

The build needs Google Benchmark from Conan: `run_all.sh` uses an existing
`exercises/build/*/generators/conan_toolchain.cmake`, or runs `conan install` into
`build/conan` (run `conan profile detect` once first).

A Conan toolchain file sets `CMAKE_CXX_COMPILER` itself, over any `-D` on the command line, so
one toolchain shared by both builds made the whole clang column of the 2026-12-14 run gcc
binaries. `run_all.sh` now picks a toolchain per compiler, wraps it so that the compiler it was
asked for wins, and stops if a build directory's cache names another compiler: delete that
`build/<name>` and run again.

Google Benchmark's `benchmark_main` re-executes the program once with address randomization off.
A tool that works through `LD_PRELOAD` (heaptrack) then traces only the first, short-lived
process: run it under `setarch -R`, as the manifest does, so that there is no re-exec.

### Before measuring

```bash
# counters for a normal user, and kernel symbols in perf report
sudo sysctl kernel.perf_event_paranoid=1 kernel.kptr_restrict=0
# a fixed frequency: the performance governor on every core ...
sudo cpupower frequency-set -g performance
# ... and turbo off (Intel; on AMD: echo 0 | sudo tee /sys/devices/system/cpu/cpufreq/boost)
echo 1 | sudo tee /sys/devices/system/cpu/intel_pstate/no_turbo
sudo -v                               # so that the root entries can use sudo -n
```

Turbo off gives repeatable numbers, but lower ones than the room's laptops. Either is
defensible; `machine.txt` records which it was, and the slides should say so.

**Isolated cores** make the jitter and latency entries mean what their slides say, and are a
need of the chapter 8 isolated-core TODOs. Add to the kernel command line (in
`/etc/default/grub`, `GRUB_CMDLINE_LINUX_DEFAULT`, then `sudo update-grub` and reboot), with
the core numbers of the machine:

```text
isolcpus=nohz,domain,managed_irq,8-11 nohz_full=8-11 rcu_nocbs=8-11 irqaffinity=0-7
```

The harness then pins to those cores by default.

**A hybrid CPU** (Intel 12th generation and later: performance and efficiency cores): pin to
performance cores only. The kernel lists them in `/sys/devices/cpu_core/cpus` (efficiency
cores: `/sys/devices/cpu_atom/cpus`), and the default core choice uses it. The concurrency
chapter needs four cores of the *same* kind, on different physical cores (not two SMT threads
of one). Measuring the chapter 6 scaling slides on a mix of P and E cores gives curves that
bend for the wrong reason; its TODO asks to know which is which.

**Nothing else running**: no browser, no IDE indexing, no other benchmark; on a server,
nothing but sshd. `machine.txt` records the load average and the busiest processes at the
start, and `run_all.sh` warns about a load above 1, about a governor that is not
`performance`, turbo, missing isolation and virtualization.

### How long it takes

The build (gcc and clang, about 400 targets each) takes about 10 minutes on 16 cores. Then
208 distinct Google Benchmark commands, 1,634 benchmarks, each repeated 5 to 11 times: about
**2 hours** (`runner.py --estimate --results /tmp/x --cores 2` recomputes it from the current
builds and manifest). The 148 program and script commands take about **2 hours** more,
extrapolated from a sample timed here; the slowest are the chapter 6 programs run 5 to 9 times
on four cores, `jitter_solution` (20 million gaps, several runs, pinned and not), the capstone's
`measure_passes.sh` (5 rounds of the starting point and nine passes) and the 50-run gates. Expect **4 to 5 hours**
for everything. Each command's duration is recorded in `status.jsonl`, so a second run can be
planned from the first, or split with `--only` (e.g. one chapter per session: `--only '^06-'`).

A `--quick` run of every entry takes about 45 minutes and is only good for checking that every
command still runs and every regex still matches.

## Applying a run to the slides

Every chart, table, timing and number on a slide comes from a full run of `run_all.sh` (the long,
precise one), never from a demo. A demo is what the room sees live: it may run a smaller size,
fewer repetitions or a `--quick` mode so it finishes in seconds, and its numbers may differ from
the slide's; the slide does not change to match it.

```bash
./compare.py results/<host>-<date> --worklist          # run_all.sh already did it
```

`WORKLIST.md` opens with the procedure, so a person or a session that did not write these
scripts can act on a run, not just start it. In short:

- **A. Values beyond the threshold**, per slide: the old value, the new one rounded the way the
  slide writes it, and where it lives: a markdown `table`, a ```vega_lite `chart` (the point's
  label), an `svg:` file, `text` or `code`. An entry is updated as a whole, never one value of
  it, so a table never mixes two machines; and if the claim of the slide no longer holds, the
  bullet is rewritten or reported, not just renumbered.
- **B. TODOs the run resolved**: the entry's comment says what to fill; the `TODO` line becomes
  a `- Measured:` line.
- **C.** outputs to read by hand, **D.** what was skipped and why, **E.** the `TODO` notes no
  script runs (listed in `ignored_notes` of the manifest).
- **F. Demos**: each demo's status, time and the end of its output, next to the `- Demo:` note
  that tells the presenter what to point at. A failed demo, one slower than 30 s, or an output
  that no longer shows what the note says, is fixed in `demos.json` or in the note.

After editing, `./compare.py <results> --accept '<entry ids>'` writes the new values into the
manifest, so the next run is compared with the slides as they are now; then
`./compare.py --check-notes` and `../demo --check` must come out clean.

## Reading the comparison

```text
=== Chapter 04 ==========
Range-`for` by value   [04-range-for-by-value]   04 - Optimizing CPU-bound code/slides.md:136
    value                                           slide          new unit     ratio
    auto name                                        9.10         9.42 us       x1.04
  ! const auto& name                                 1.20         2.10 us       x1.75
```

`!` marks a ratio beyond the threshold (15% by default), `?` a value that cannot be compared:
not measured, a placeholder on the slide (`<ipc>`, `TODO`), or a value marked `unparsed`, whose
raw output is named so a person can read it. The file and line are where the note is *now*
(found again by its text if the slides were edited since the manifest was written). Notes too
vague to reproduce exactly are printed with their `vague:` text; the manifest's choice for
them is in the entry's `comment`.

The slides move on after the manifest was written. `./compare.py --check-notes` lists the
notes the manifest no longer finds (reworded or removed) and the `- Measured:`/`TODO` lines it
does not know; an entry whose note was reworded since keeps the old text in `note_was`, so its
command can be checked against the new wording.

To update a slide: change the table, the vega_lite data or the SVG text (`where` says which),
then the `- Measured:` note if the command changed. When notes are added, moved to a new slide
or reworded, update `manifest.json` (its `line` and `note` locate the entry).

## The manifest

`manifest.json` holds `deck` (the slides directory, for relocating notes) and `entries`, one
per note:

```jsonc
{
  "id": "04-range-for-by-value",          // chapter + slide-title slug (+ -N if repeated, -todo)
  "chapter": 4,
  "slide_title": "Range-`for` by value",
  "file": "04 - Optimizing CPU-bound code/slides.md",  // relative to the deck directory
  "line": 136,                             // the note's line, 1-based
  "note": "- Measured: `demo_copies --benchmark_filter=range_for`",   // verbatim, for relocation
  "kind": "benchmark",   // benchmark | program | script | perf | manual | none
  "compilers": ["gcc"],  // what the slide's numbers were built with
  "cores": 1,            // how many cores the entry pins to
  "needs": [],           // any of: root perf counters c2c strace heaptrack valgrind flamegraph
                         //   numa2 isolated smt tbb jemalloc llvm-profdata gbench-compare
  "repetitions": 5,      // Google Benchmark repetitions, or program runs
  "commands": [
    {
      "name": "gcc",                       // unique within the entry; output <id>.<name>.json/.txt
      "compiler": "gcc",                   // whose build dir {bin} points at
      "cmd": "{bin}/04-cpu/demo_copies --benchmark_filter=range_for",   // run with bash -c
      "format": "gbench",                  // gbench | text
      "pin": true,                         // runner wraps it in taskset -c {cores}
      "runs": 1,                           // text only: how many runs (default: repetitions)
      "quick_cmd": "...",                  // optional: used instead of cmd under --quick
      "timeout": 900,                      // seconds, optional
      "needs": []                          // optional: overrides the per-command inference
    }
  ],
  "values": [                              // or the string "unparsed"
    {
      "label": "auto name",
      "slide": 9.1,                        // a number; a string for a placeholder or a claim;
                                           //   null with where "helper" for a ratio's input
      "unit": "us",                        // ns us ms s convert; any other unit is taken as is
      "where": "table",                    // table | chart | text | code | svg:img/<file> | helper | new
      "command": "gcc",                    // which command produced it
      // either a Google Benchmark result ...
      "bench": "^range_for_by_value$",     // regex searched in run_name
      "field": "real_time",                // real_time (default) | cpu_time | ns_per_item | <counter>
      "aggregate": "median",               // median (default) | mean | min | max | stddev | cv | BigO | RMS
      // ... or text output
      "regex": "p50 ([0-9.]+) ns",         // one group, multiline; matched in each run's output
      "match": 0,                          // which match within a run (-1: the last)
      // ... or derived from two other values of this entry
      "ratio": ["label A", "label B"],     // A / B
      "measured_unit": "ns",               // unit of a regex or counter result, to convert from
      "scale": 0.001,                      // then multiply ...
      "per": 1024                          // ... and divide (time per element)
    }
  ],
  "vague": null,       // or "vague: <what the note lacks to reproduce it exactly>"
  "comment": ""        // the choices made where the note was silent, and anything else
}
```

`aggregate` is computed over the repetitions (or over the program runs for a regex): `min` and
`max` from the individual repetitions, the others from Google Benchmark's own aggregate rows.
`real_time`/`cpu_time` are converted from the benchmark's `time_unit`; `ns_per_item` is
`1e9 / items_per_second`; other counters are taken as they are unless `measured_unit` says
otherwise.

Placeholders in `cmd`: `{bin}` the compiler's build directory, `{src}` the exercises
directory, `{core}` the first configured core, `{cores}` the first `cores` of them as a
taskset list, `{core0}`, `{core1}`, ... each of those, `{out}` the results directory (also the
working directory), `{id}` the entry id, `{name}` the command name, `{reps}` the repetitions,
`{sudo}` `sudo -n` or nothing when root, `{cxx_gcc}`/`{cxx_clang}` the compilers,
`{flamegraph}` the FlameGraph scripts directory. Other braces (awk, `${...}`) are left alone.

For `format: gbench` the runner appends `--benchmark_repetitions`, `--benchmark_out=<results>/<id>.<name>.json`
and `--benchmark_out_format=json` (and `--benchmark_min_time=0.05s` under `--quick`), so `cmd`
names only the target and its filter; a command wrapped in `bash -c '...' _` passes them on
with `"$@"`. A text command's output, all runs, goes to `<id>.<name>.txt`, each run after a
`### run N` line. An identical command already run in the same session is not run again: its
output is copied.

A need applies to a command only when the command uses it (`perf` when the command runs
`perf`, `root` when it uses `{sudo}`, `isolated` always), unless the command lists its own
`needs`.
