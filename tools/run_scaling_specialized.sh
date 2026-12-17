#!/bin/bash
# Scaling test beyond the official sizes: random recursive in-/out-trees with
# n = 10^4, 10^5, 10^6, 2*10^6 (tools/generate_random_recursive_forest.py,
# seed 0), HIPaC, HIPaC-local, KPR (resp. HOPaC, HOPaC-local, KPR) in the same
# process, 3 repetitions, randomized order (shuffle seed 4), one P-core.
# Usage: tools/run_scaling_specialized.sh <core>
# Output: results/raw_specialized/scaling.csv
set -eu
cd "$(dirname "$0")/.."
CORE=$1
DIR=instances/scaling_specialized
OUT=results/raw_specialized/scaling.csv
mkdir -p "${DIR}" results/raw_specialized
for n in 10000 100000 1000000 2000000; do
  for t in in out; do
    f=${DIR}/${t}_n${n}_seed0.pcf
    [ -f "$f" ] || python3 tools/generate_random_recursive_forest.py "$n" "$t" "$f" 0
  done
done
rm -f "${OUT}"
for n in 10000 100000 1000000 2000000; do
  taskset -c "${CORE}" build/pcf_benchmark --instance ${DIR}/in_n${n}_seed0.pcf \
    --algorithms hipac,hipac_local,kpr --repetitions 3 --shuffle-seed 4 --campaign-id scaling_in \
    | { [ -s "${OUT}" ] && tail -n +2 || cat; } >> "${OUT}"
  taskset -c "${CORE}" build/pcf_benchmark --instance ${DIR}/out_n${n}_seed0.pcf \
    --algorithms hopac,hopac_local,kpr --repetitions 3 --shuffle-seed 4 --campaign-id scaling_out \
    | tail -n +2 >> "${OUT}"
done
echo "wrote ${OUT}"
