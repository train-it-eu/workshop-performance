#!/bin/bash
# Exercise: Faster without touching the code
# Solution
#
# Builds sensor_report five ways and prints what each build measures.
#   usage: build_variants.sh [g++-N|clang++-N] [core]     (default: the newest released g++-N on the PATH)
#
# The steps are what a build system does for you:
#   LTO   -flto at compile AND link time: the linker hands all seven files to the
#         optimizer as one, so read_number() and is_digit() can be inlined into
#         parse_line(), and the limits become constants in is_valid()
#   PGO   build with -fprofile-generate, run on a representative input, rebuild with
#         -fprofile-use: the compiler now knows which branch is taken and which
#         function is hot

set -e
newest_release() {   # never a trunk snapshot, e.g. Ubuntu 26.04's g++-16 "(experimental)"
  local c
  for c in $(compgen -c | grep -E '^g\+\+-[0-9]+$' | sort -uV -r); do
    "$c" --version | head -1 | grep -qiE 'experimental|prerelease|trunk|git' || { echo "$c"; return; }
  done
}
cxx=${1:-$(newest_release)}
core=${2:-3}
src=$(dirname "$(readlink -f "$0")")
out=$(mktemp -d)
sources="$src/main.cpp $src/generate.cpp $src/text.cpp $src/parse.cpp $src/limits.cpp $src/validate.cpp $src/stats.cpp"
common="-std=c++23 -g -fno-omit-frame-pointer -Wall -Wextra"
if [[ $cxx == clang* ]]; then
  lto="-flto"
  use_quietly=""
else
  lto="-flto=auto"                  # auto: as many parallel jobs as there are cores
  use_quietly="-Wno-missing-profile"  # generate.cpp did not run in the training
fi

measure() {  # name
  printf '%-28s' "$1"
  taskset -c "$core" "$out/$1" | tail -1
}

build() {  # name flags...
  local name=$1
  shift
  $cxx $common "$@" $sources -o "$out/$name"
}

build O2 -O2
measure O2

build O3 -O3
measure O3

build O2_lto -O2 $lto
measure O2_lto

# PGO, step 1: an instrumented build, run on the training input
build O2_lto_instrumented -O2 $lto -fprofile-generate="$out/profile"
taskset -c "$core" "$out/O2_lto_instrumented" 200000 3 > /dev/null
if [[ $cxx == clang* ]]; then
  # clang writes raw profiles that have to be merged first
  llvm-profdata${cxx#clang++} merge -o "$out/profile.profdata" "$out/profile"
  profile="$out/profile.profdata"
else
  profile="$out/profile"
fi

# PGO, step 2: the build that ships
build O2_lto_pgo -O2 $lto -fprofile-use="$profile" $use_quietly
measure O2_lto_pgo

build O3_lto_pgo -O3 $lto -fprofile-use="$profile" $use_quietly
measure O3_lto_pgo

rm -rf "$out"
