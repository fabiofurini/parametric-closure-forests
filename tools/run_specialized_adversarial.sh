#!/bin/bash
# Adversarial test of HIPaC/HOPaC: v0.4.0 data structures vs the December 2026
# ones (global and local selection) vs KPR, one process per algorithm (so peak RSS is per algorithm).
#
# Usage: tools/run_specialized_adversarial.sh <old-pcf_benchmark> <core> [sizes]
#   <old-pcf_benchmark>  a pcf_benchmark built from the commit before the change
#                        (e.g. git worktree add /tmp/old cc541c1 && build it)
#   <core>               CPU to pin to (taskset)
# Output: results/raw_specialized/adversarial.csv (raw pcf_benchmark rows plus a
# first column "version" = old / new) and adversarial.failures.txt.
set -u
cd "$(dirname "$0")/.."
OLD=$1; CORE=$2; SIZES=${3:-1000,2000,4000,8000,16000,32000}
NEW=build/pcf_benchmark
INST=instances/specialized_adversarial
OUTDIR=results/raw_specialized
mkdir -p "$OUTDIR"
python3 tools/generate_adversarial_specialized.py --output "$INST" --sizes "$SIZES"
out=$OUTDIR/adversarial.csv; fail=$OUTDIR/adversarial.failures.txt
rm -f "$out" "$fail"; first=1
for f in $(ls "$INST"/*.pcf | sort -t_ -k3 -V); do
  case $f in *_in_*) alg=hipac;; *) alg=hopac;; esac
  for run in "old:$OLD:$alg" "new:$NEW:$alg" "new:$NEW:${alg}_local" "new:$NEW:kpr"; do
    IFS=: read -r ver bin a <<< "$run"
    res=$(timeout 600 taskset -c "$CORE" "$bin" --instance "$f" --algorithms "$a" \
            --repetitions 3 --campaign-id specialized_adversarial 2>&1)
    if [ $? -ne 0 ]; then echo "FAIL,$ver,$(basename "$f"),$a,$(echo "$res" | tail -1)" >> "$fail"; continue; fi
    if [ $first = 1 ]; then echo "version,$(echo "$res" | head -1)" > "$out"; first=0; fi
    echo "$res" | tail -n +2 | sed "s/^/$ver,/" >> "$out"
  done
done
echo DONE
