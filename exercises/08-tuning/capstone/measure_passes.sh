#!/bin/bash
# Measures the capstone after every pass: each binary several times, interleaved, and for every
# statistic the best of the runs (the run its neighbours on the machine disturbed least).
#   measure_passes.sh <build dir of 08-tuning/capstone> <service core> <publisher core> [runs] [batches]
dir="$1"; a="$2"; b="$3"; runs="${4:-5}"; batches="${5:-500}"
tmp=$(mktemp -d)
for ((r = 0; r < runs; ++r)); do
  taskset -c "$a,$b" "$dir/telemetry" 10000 100 "$a" "$b" | sed -n 's/average per batch: \(.*\) ms/\1/p' >> "$tmp/start"
  for p in 1 2 3 4 5 6 7 8 9; do
    n=$batches; [ "$p" -le 2 ] && n=$((batches / 5))
    taskset -c "$a,$b" "$dir/solution/telemetry_pass$p" 10000 "$n" "$a" "$b" |
      sed -n 's/.*min \(.*\) ms, p50 \(.*\) ms, p99 \(.*\) ms, max \(.*\) ms/\1 \2 \3 \4/p' >> "$tmp/pass$p"
  done
done
best() { sort -n | head -1; }
echo "as provided: average $(best < "$tmp/start") ms"
for p in 1 2 3 4 5 6 7 8 9; do
  echo "pass$p: min $(cut -d' ' -f1 "$tmp/pass$p" | best) ms, p50 $(cut -d' ' -f2 "$tmp/pass$p" | best) ms," \
       "p99 $(cut -d' ' -f3 "$tmp/pass$p" | best) ms, max $(cut -d' ' -f4 "$tmp/pass$p" | best) ms"
done
rm -r "$tmp"
