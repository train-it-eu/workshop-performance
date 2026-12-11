#!/bin/bash
# Runs a gate many times and counts how often it failed.
#   run_gate.sh <gate binary> refactored|regressed [runs]
gate="$1"; candidate="$2"; runs="${3:-50}"; failed=0
for ((i = 0; i < runs; ++i)); do "$gate" "$candidate" > /dev/null || failed=$((failed + 1)); done
echo "$candidate: failed $failed of $runs runs"
