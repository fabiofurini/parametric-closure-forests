#!/bin/bash
# Driver of the single-process KPR test (16 Dec 2026).
# Usage: run.sh <instance-dir> <pcf_benchmark> <out-dir>
# Each algorithm runs in its own process, so peak_rss_kib is per algorithm.
# Repetitions: 3 (1 at n = 10^6); timeout 600 s per call.
S_INST=$1; B=$2; OUT=$3
out=$OUT/results.csv; rm -f "$out" "$OUT/failures.txt"
first=1
for f in $(ls "$S_INST"/*.pcf | sort -t_ -k2); do
  case $f in *n1000000*) reps=1;; *) reps=3;; esac
  for alg in kpr hpac rac; do
    res=$(timeout 600 "$B" --instance "$f" --algorithms $alg --repetitions $reps --campaign-id kpr_check 2>&1)
    if [ $? -ne 0 ]; then echo "FAIL,$(basename "$f"),$alg,$(echo "$res"|tail -1)" >> "$OUT/failures.txt"; continue; fi
    if [ $first = 1 ]; then echo "$res" | head -1 > "$out"; first=0; fi
    echo "$res" | tail -n +2 >> "$out"
  done
done
echo DONE
