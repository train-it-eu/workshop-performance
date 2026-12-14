#!/bin/bash
# Re-measures every number of the workshop's slides: records the machine, builds the exercises
# with gcc and clang, runs every entry of manifest.json pinned to the chosen cores, then runs
# every demo of ../demos.json once, as the room would see it.
#
#   run_all.sh [--only <regex>] [--quick] [--skip-root] [--cores "<list>"] [--no-build]
#              [--compilers gcc,clang] [--results <dir>] [--dry-run] [--no-demos] [--demos <regex>]
#
# Then:  ./compare.py results/<host>-<date> --worklist
# See README.md for what to set up on the machine first.
#
# FOR THE SESSION THAT RUNS THIS (native Ubuntu, bare metal):
#   The run is not the deliverable; the slides changed by it are. After the run, generate
#   results/<host>-<date>/WORKLIST.md with compare.py --worklist and work through it: it says,
#   per slide, which numbers to replace and where they live (table, vega_lite chart, SVG,
#   prose), which TODOs the run resolved and what each asks for, the notes no script can run,
#   and each demo's output next to the note telling the presenter what to show. Its first
#   section is the procedure, including the checks to run before handing over. Edit the
#   slides; do not commit or push them (Mateusz reviews first).
set -uo pipefail
# perf and the programs print numbers in the locale (pl_PL: "1 196,72"); the manifest's regexes read the C locale
export LC_ALL=C

here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/.." && pwd)
only="" quick="" skip_root="" cores="" build=1 dry="" compilers="gcc,clang" results=""
demos=default
# The newest released g++-N and clang++-N on the PATH: Train IT always measures on the newest compiler
# releases, never on a trunk snapshot (Ubuntu 26.04's g++-16 is one: "16.0.1 20260322 (experimental)").
newest() {
  local c
  for c in $(compgen -c | grep -E "^$1[0-9]+$" | sort -uV -r); do
    if "$c" --version 2>/dev/null | head -1 | grep -qiE 'experimental|prerelease|trunk|git'; then
      echo "skipping $c: not a release ($("$c" --version | head -1))" >&2
    else
      echo "$c"; return
    fi
  done
}
CXX_GCC=${CXX_GCC:-$(newest 'g\+\+-')}
CXX_CLANG=${CXX_CLANG:-$(newest 'clang\+\+-')}
export CXX_GCC CXX_CLANG

usage() { sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }
while [[ $# -gt 0 ]]; do
  case $1 in
    --only) only=$2; shift 2 ;;
    --quick) quick=--quick; shift ;;
    --skip-root) skip_root=--skip-root; shift ;;
    --cores) cores=$2; shift 2 ;;
    --no-build) build=0; shift ;;
    --compilers) compilers=$2; shift 2 ;;
    --results) results=$2; shift 2 ;;
    --dry-run) dry=--dry-run; build=0; shift ;;
    --no-demos) demos=""; shift ;;
    --demos) demos=$2; shift 2 ;;
    -h|--help) usage ;;
    *) echo "unknown option: $1" >&2; usage 1 ;;
  esac
done

host=$(hostname -s)
results=${results:-$here/results/$host-$(date +%Y-%m-%d)$( [[ -n $quick ]] && echo -quick )}
mkdir -p "$results"
machine=$results/machine.txt

# ---------------------------------------------------------------------------------------------
# The cores to pin to. Default: the isolated cores if there are any; otherwise one hardware
# thread per physical performance core, highest numbers first (cpu0 takes most interrupts),
# never cpu0 or its SMT sibling.
cpu_list_expand() {  # "2-4,7" -> "2 3 4 7"
  local IFS=, part
  for part in $1; do
    if [[ $part == *-* ]]; then seq "${part%-*}" "${part#*-}"; elif [[ -n $part ]]; then echo "$part"; fi
  done | tr '\n' ' '
}
auto_cores() {
  local iso
  iso=$(cat /sys/devices/system/cpu/isolated 2>/dev/null)
  if [[ -n $iso ]]; then echo "$iso"; return; fi
  local candidates
  if [[ -r /sys/devices/cpu_core/cpus ]]; then          # Intel hybrid: P-cores only
    candidates=$(cpu_list_expand "$(cat /sys/devices/cpu_core/cpus)")
  else
    candidates=$(cpu_list_expand "$(cat /sys/devices/system/cpu/online)")
  fi
  local cpu0_sib picked="" seen=" " c first
  cpu0_sib=" $(cpu_list_expand "$(cat /sys/devices/system/cpu/cpu0/topology/thread_siblings_list)") "
  for c in $(echo "$candidates" | tr ' ' '\n' | sort -rn); do
    [[ $cpu0_sib == *" $c "* ]] && continue
    first=$(cpu_list_expand "$(cat /sys/devices/system/cpu/cpu$c/topology/thread_siblings_list)" | awk '{print $1}')
    [[ $seen == *" $first "* ]] && continue               # one thread per physical core
    seen+="$first "
    picked+="$c,"
    [[ $(tr -cd , <<<"$picked" | wc -c) -ge 4 ]] && break
  done
  echo "${picked%,}"
}
cores=${cores:-$(auto_cores)}

# ---------------------------------------------------------------------------------------------
record_machine() {
  local f cpu
  {
    echo "# Machine record, $(date -Iseconds)"
    echo "host: $(hostname)"
    echo "kernel: $(uname -a)"
    echo "os: $(. /etc/os-release 2>/dev/null; echo "${PRETTY_NAME:-unknown}")"
    echo "virtualization: $(systemd-detect-virt 2>/dev/null || echo unknown)"
    echo "kernel command line: $(cat /proc/cmdline)"
    echo
    echo "## CPU"
    lscpu 2>/dev/null
    echo
    lscpu -e=CPU,CORE,SOCKET,NODE,ONLINE,MAXMHZ,MINMHZ 2>/dev/null
    echo
    echo "performance cores (cpu_core): $(cat /sys/devices/cpu_core/cpus 2>/dev/null || echo 'not exposed (not a hybrid CPU, or a VM)')"
    echo "efficiency cores (cpu_atom): $(cat /sys/devices/cpu_atom/cpus 2>/dev/null || echo 'not exposed')"
    echo "SMT active: $(cat /sys/devices/system/cpu/smt/active 2>/dev/null || echo unknown)"
    echo "isolated cores: '$(cat /sys/devices/system/cpu/isolated 2>/dev/null)'"
    echo "nohz_full: '$(cat /sys/devices/system/cpu/nohz_full 2>/dev/null)'"
    echo "pinned to: $cores"
    echo
    echo "## Frequency"
    echo "scaling driver: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_driver 2>/dev/null || echo 'none (no cpufreq: a VM?)')"
    for cpu in $(cpu_list_expand "$cores"); do
      f=/sys/devices/system/cpu/cpu$cpu/cpufreq
      echo "cpu$cpu: governor $(cat $f/scaling_governor 2>/dev/null || echo -)," \
           "epp $(cat $f/energy_performance_preference 2>/dev/null || echo -)," \
           "min $(cat $f/scaling_min_freq 2>/dev/null || echo -) max $(cat $f/scaling_max_freq 2>/dev/null || echo -) kHz"
    done
    echo "governors (all cores): $(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor 2>/dev/null | sort | uniq -c | tr '\n' ' ')"
    echo "intel_pstate no_turbo: $(cat /sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null || echo -)"
    echo "cpufreq boost: $(cat /sys/devices/system/cpu/cpufreq/boost 2>/dev/null || echo -)"
    echo "transparent huge pages: $(cat /sys/kernel/mm/transparent_hugepage/enabled 2>/dev/null)"
    echo
    echo "## Memory and NUMA"
    free -h
    numactl --hardware 2>/dev/null || echo "numactl: not installed; nodes: $(ls -d /sys/devices/system/node/node* 2>/dev/null | wc -l)"
    echo
    echo "## Toolchain"
    echo "gcc: $($CXX_GCC --version 2>/dev/null | head -1 || echo "$CXX_GCC missing")"
    echo "clang: $($CXX_CLANG --version 2>/dev/null | head -1 || echo "$CXX_CLANG missing")"
    echo "glibc: $(ldd --version 2>/dev/null | head -1)"
    echo "cmake: $(cmake --version 2>/dev/null | head -1)"
    echo "conan: $(conan --version 2>/dev/null)"
    echo "python: $(python3 --version 2>&1); scipy: $(python3 -c 'import scipy; print(scipy.__version__)' 2>/dev/null || echo no)"
    echo
    echo "## Profiling tools"
    echo "perf: $(perf --version 2>&1 | head -1)"
    echo "perf_event_paranoid: $(cat /proc/sys/kernel/perf_event_paranoid 2>/dev/null)"
    echo "kptr_restrict: $(cat /proc/sys/kernel/kptr_restrict 2>/dev/null)"
    echo "hardware counters: $(perf stat -x, -e instructions true 2>&1 | grep -q 'instructions' && ! perf stat -x, -e instructions true 2>&1 | grep -q 'not supported' && echo yes || echo no)"
    echo "strace: $(strace -V 2>/dev/null | head -1 || echo no)"
    echo "valgrind: $(valgrind --version 2>/dev/null || echo no)"
    echo "heaptrack: $(command -v heaptrack || echo no)"
    echo "jemalloc: $(ldconfig -p | grep -o '/[^ ]*libjemalloc.so.2' | head -1 || echo no)"
    echo "cpupower: $(command -v cpupower || echo no)"
    echo "GBENCH_COMPARE: ${GBENCH_COMPARE:-unset}"
    echo "FLAMEGRAPH_DIR: ${FLAMEGRAPH_DIR:-unset}"
    echo
    echo "## Load at start (should be idle)"
    cat /proc/loadavg
    ps -eo pcpu,pid,comm --sort=-pcpu | head -8
  } > "$machine" 2>&1

  # The warnings that make numbers incomparable, on screen as well as in the record.
  local warn=()
  for cpu in $(cpu_list_expand "$cores"); do
    f=/sys/devices/system/cpu/cpu$cpu/cpufreq/scaling_governor
    [[ -r $f && $(cat $f) != performance ]] && warn+=("cpu$cpu governor is $(cat $f), not performance")
  done
  [[ $(cat /sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null) == 0 ]] && warn+=("turbo is on: numbers depend on temperature (recorded, not fatal)")
  [[ $(cat /sys/devices/system/cpu/cpufreq/boost 2>/dev/null) == 1 ]] && warn+=("boost is on (recorded, not fatal)")
  [[ -z $(cat /sys/devices/system/cpu/isolated 2>/dev/null) ]] && warn+=("no isolated cores")
  [[ $(systemd-detect-virt 2>/dev/null) != none ]] && warn+=("virtualized: $(systemd-detect-virt 2>/dev/null)")
  local load
  load=$(cut -d' ' -f1 /proc/loadavg)
  awk -v l="$load" 'BEGIN { exit !(l > 1.0) }' && warn+=("load average $load: something else is running")
  if [[ ${#warn[@]} -gt 0 ]]; then
    { echo; echo "## Warnings"; printf -- '- %s\n' "${warn[@]}"; } >> "$machine"
    printf 'WARNING: %s\n' "${warn[@]}" >&2
  fi
}

# ---------------------------------------------------------------------------------------------
find_toolchain() {
  # $1: gcc or clang. Each compiler takes its own Conan toolchain when there is one (the devcontainer
  # installs gcc-16-23 and clang-23-23): another compiler's carries that compiler's flags.
  local t name=${1:-gcc} cxx
  [[ -n ${CONAN_TOOLCHAIN:-} ]] && { echo "$CONAN_TOOLCHAIN"; return; }
  case $name in gcc) cxx=$CXX_GCC ;; clang) cxx=$CXX_CLANG ;; esac
  t=$(find "$here/build/conan" "$src/build" -path "*/$name-$("$cxx" -dumpversion | cut -d. -f1)-*/conan_toolchain.cmake" 2>/dev/null | head -1)
  [[ -n $t ]] && { echo "$t"; return; }
  t=$(find "$here/build/conan" "$src/build" -name conan_toolchain.cmake 2>/dev/null | head -1)
  if [[ -z $t ]]; then
    echo "no Conan toolchain: running conan install for Google Benchmark" >&2
    conan install "$src" -b missing -s build_type=RelWithDebInfo -s compiler=gcc \
      -s compiler.version="$($CXX_GCC -dumpversion | cut -d. -f1)" -s compiler.cppstd=23 \
      -s compiler.libcxx=libstdc++11 -c tools.build:compiler_executables="{\"cpp\": \"$CXX_GCC\"}" \
      -of "$here/build/conan" >&2 || return 1
    t=$(find "$here/build/conan" -name conan_toolchain.cmake | head -1)
  fi
  echo "$t"
}

build_all() {
  local tc name cxx
  for name in ${compilers//,/ }; do
    case $name in gcc) cxx=$CXX_GCC ;; clang) cxx=$CXX_CLANG ;; *) echo "unknown compiler $name" >&2; exit 1 ;; esac
    command -v "$cxx" > /dev/null || { echo "$cxx not found: install it, or set CXX_${name^^}" >&2; exit 1; }
    tc=$(find_toolchain "$name") || { echo "conan install failed" >&2; exit 1; }
    echo "building with $cxx into build/$name (log: $results/build-$name.log)"
    # Conan's toolchain says set(CMAKE_CXX_COMPILER "g++-N"), which beats -DCMAKE_CXX_COMPILER: on
    # 2026-12-14 the whole clang column was a second gcc run. A wrapper sets the compiler after it.
    mkdir -p "$here/build"
    printf 'include("%s")\nset(CMAKE_CXX_COMPILER "%s")\n' "$tc" "$(command -v "$cxx")" > "$here/build/$name-toolchain.cmake"
    {
      cmake -S "$src" -B "$here/build/$name" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$here/build/$name-toolchain.cmake" \
            -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER="$cxx" &&
      cmake --build "$here/build/$name" -- -k 0     # keep going: one broken target is reported, not fatal
    } > "$results/build-$name.log" 2>&1
    local got
    got=$(sed -n 's/^CMAKE_CXX_COMPILER:[A-Z]*=//p' "$here/build/$name/CMakeCache.txt")
    if [[ $(readlink -f "$(command -v "$got")") != $(readlink -f "$(command -v "$cxx")") ]]; then
      echo "build/$name was configured with $got, not $cxx: delete build/$name and run again" >&2; exit 1
    fi
    if [[ $? -ne 0 ]]; then
      echo "WARNING: the $name build has failures; entries using those targets will fail:" >&2
      grep -E '^FAILED:' "$results/build-$name.log" | sed 's/^/  /' >&2
      grep -E '^FAILED:' "$results/build-$name.log" >> "$results/build-failures.txt"
    fi
  done
}

[[ -z $dry ]] && record_machine
[[ $build -eq 1 ]] && build_all

python3 "$here/runner.py" --results "$results" --cores "$cores" --compilers "$compilers" \
  --cxx-gcc "$CXX_GCC" --cxx-clang "$CXX_CLANG" \
  ${only:+--only "$only"} $quick $skip_root $dry ${FLAMEGRAPH_DIR:+--flamegraph "$FLAMEGRAPH_DIR"}
rc=$?

# The demos: every one once, unattended, the way the presenter will run it live. By default only
# on a full run; with --only, pass --demos <regex on demo ids such as '^5-'> to include them.
[[ $demos == default ]] && demos=$( [[ -z $only && -z $quick ]] && echo . )
if [[ -z $dry && -n $demos ]]; then
  echo "running the demos (outputs: $results/demos)"
  "$src/demo" --run-all "$results/demos" --only "$demos" || echo "WARNING: some demos failed: see the worklist" >&2
fi

if [[ -z $dry ]]; then
  "$here/compare.py" "$results" --worklist > /dev/null
  echo "results: $results"
  echo "next:    read $results/WORKLIST.md and apply it to the slides (its first section says how)"
fi
exit $rc
