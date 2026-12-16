#!/usr/bin/env bash
# Paired KPR campaign (December 2026): reruns a reduced version of the
# official test beds of campaigns B, C, D and E -- every size, density,
# coefficient family and topology, but seeds 0-2 of 10 (30% of the
# instances) -- (docs/EXPERIMENTAL_PROTOCOL.md) with KPR added to
# the headline algorithms, in the SAME pcf_benchmark invocation, so that KPR
# is timed under exactly the conditions of HPaC, RaC and HIPaC/HOPaC
# (randomized per-repetition order, same repetitions, timeout and memory
# ceiling as the official campaigns). Instances are regenerated
# deterministically into instances/kpr_* and each file is checked against
# the sha256 recorded in instances/manifests/*.json.
#
# Six lanes run in parallel, each pinned to one physical P-core (one
# hardware thread per core). Raw CSVs go to results/raw_kpr/, logs to
# results/logs/kpr_<lane>_<stamp>.log; the official results/raw/ is untouched.
#
# Usage: tools/run_kpr_campaigns.sh            (all lanes)
#        tools/run_kpr_campaigns.sh <lane>      (one lane, in the foreground)
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=build/pcf_benchmark
GEN_RANDOM="python3 tools/generate_random_instances.py"
GEN_STRUCT="python3 tools/generate_structured_instances.py"
RUN="python3 tools/run_benchmark.py"
MEM_LIMIT_KIB=8000000
TIMEOUT_S=300
OUT=results/raw_kpr
LOGDIR=results/logs
STAMP=${PCF_STAMP:-$(date -u +%Y%m%d_%H%M)}
mkdir -p "${OUT}" "${LOGDIR}"

run() { # run <core> <instances-dir> <algorithms> <repetitions> <campaign-id> <shuffle-seed> [tag]
  local core=$1 dir=$2 algs=$3 reps=$4 cid=$5 seed=$6 tag=${7:-}
  local out=${OUT}/${cid}${tag:+_${tag}}_${algs//,/-}.csv
  echo "=== $(date -u +%FT%TZ) ${cid}${tag:+ [${tag}]} :: ${algs} (${reps} reps) on ${dir} -> ${out} ==="
  taskset -c "${core}" ${RUN} --binary "${BIN}" --instances "${dir}" --output "${out}" \
    --algorithms "${algs}" --repetitions "${reps}" --campaign-id "${cid}" \
    --shuffle-seed "${seed}" --timeout-seconds "${TIMEOUT_S}" --memory-limit-kib "${MEM_LIMIT_KIB}"
}

link_subset() { # link_subset <src-dir> <dst-dir> <pattern-prefix> <sizes...>
  local src=$1 dst=$2 prefix=$3; shift 3
  rm -rf "${dst}"; mkdir -p "${dst}"
  local n
  for n in "$@"; do
    find "${src}" -maxdepth 1 -name "${prefix}${n}_*" -exec ln -sf "$(pwd)/{}" "${dst}/" \;
  done
}

prepare() {
  echo "=== environment ==="
  {
    echo "date_utc=$(date -u +%FT%TZ)"
    echo "git_commit=$(git rev-parse HEAD)"
    echo "git_branch=$(git rev-parse --abbrev-ref HEAD)"
    echo "git_status=$(git status --porcelain -uno | wc -l) modified tracked files (must be 0)"
    uname -a
    grep -m1 "model name" /proc/cpuinfo
    grep MemTotal /proc/meminfo
    gcc --version | head -1
    cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || true
  } | tee "${LOGDIR}/kpr_env_${STAMP}.log"
  if [ "$(git status --porcelain -uno | wc -l)" -ne 0 ]; then
    echo "refusing to start: tracked files are modified" >&2; exit 1
  fi
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
  cmake --build build -j > /dev/null
  local embedded head_short
  embedded=$(./build/pcf_benchmark --instance instances/mixed_tree.pcf --algorithms kpr \
               --repetitions 1 --campaign-id hashcheck 2>/dev/null | tail -1 | cut -d, -f11)
  head_short=$(git rev-parse --short=12 HEAD)
  if [ "${embedded}" != "${head_short}" ]; then
    echo "refusing to start: pcf_benchmark embeds ${embedded}, HEAD is ${head_short}" >&2; exit 1
  fi
  ./build/pcf_tests

  echo "=== instances (seeds 0-2) ==="
  local SEEDS=3
  [ -d instances/kpr_b ] || ${GEN_RANDOM} --output instances/kpr_b \
    --sizes 100,200,300,400,500,600,700,800,900,1000 --densities 0.3,0.6,0.9,1.0 --topology gen --seeds ${SEEDS}
  [ -d instances/kpr_c ] || ${GEN_RANDOM} --output instances/kpr_c \
    --sizes 10000,20000,30000,40000,50000,60000,70000,80000,90000,100000 --densities 0.3,0.6,0.9,1.0 --topology gen --seeds ${SEEDS}
  local shape topo
  for shape in path binary star; do
    [ -d instances/kpr_d_${shape} ] || ${GEN_STRUCT} --output instances/kpr_d_${shape} \
      --shape ${shape} --sizes 100,200,500,1000,2000,5000,10000,20000,50000,100000 --seeds ${SEEDS}
  done
  for topo in in out; do
    [ -d instances/kpr_e_${topo} ] || ${GEN_RANDOM} --output instances/kpr_e_${topo} \
      --sizes 100,200,300,400,500,600,700,800,900,1000,10000,20000,30000,40000,50000,60000,70000,80000,90000,100000 \
      --densities 0.3,0.6,0.9,1.0 --topology ${topo} --seeds ${SEEDS}
  done
  python3 - <<'PY'
import hashlib, json, pathlib, sys
pairs = {"kpr_b": "campaign_b", "kpr_c": "campaign_c", "kpr_d_path": "campaign_d_path",
         "kpr_d_binary": "campaign_d_binary", "kpr_d_star": "campaign_d_star",
         "kpr_e_in": "campaign_e_in", "kpr_e_out": "campaign_e_out"}
bad = 0
for sub, official in pairs.items():
    manifest = {e["path"]: e["sha256"] for e in json.load(open(f"instances/manifests/{official}.json"))["instances"]}
    files = sorted(pathlib.Path("instances", sub).glob("*.pcf"))
    for f in files:
        digest = hashlib.sha256(f.read_bytes()).hexdigest()
        if manifest.get(f.name) != digest:
            print(f"MISMATCH {f}", file=sys.stderr); bad += 1
    print(f"{sub}: {len(files)} instances, all in the official manifest with matching sha256" if not bad else f"{sub}: errors")
sys.exit(1 if bad else 0)
PY
  link_subset instances/kpr_c instances/kpr_c_low  gen_n 10000 20000 30000 40000 50000
  link_subset instances/kpr_c instances/kpr_c_high gen_n 60000 70000 80000 90000 100000
  link_subset instances/kpr_d_star instances/kpr_d_star_small star_n 100 200 500 1000 2000 5000 10000 20000
  link_subset instances/kpr_d_star instances/kpr_d_star_large star_n 50000 100000
}

# Lanes. Shuffle seeds and repetitions are those of the official campaigns.
lane_b_dpath_dbinary() {
  run 0 instances/kpr_b hpac,rac,kpr 11 kpr_campaign_b 1
  run 0 instances/kpr_d_path hpac,rac,kpr 3 kpr_campaign_d_path 3
  run 0 instances/kpr_d_binary hpac,rac,kpr 3 kpr_campaign_d_binary 3
}
lane_c_low()  { run 2 instances/kpr_c_low  hpac,rac,kpr 3 kpr_campaign_c 2 low; }
lane_c_high() { run 4 instances/kpr_c_high hpac,rac,kpr 3 kpr_campaign_c 2 high; }
lane_d_star() {
  # Same preregistered star design as the official campaign D: HPaC only up
  # to n = 20000 (its n^2 trend is established there), RaC and KPR on the
  # full range.
  run 6 instances/kpr_d_star_small hpac,rac,kpr 3 kpr_campaign_d_star 3 small
  run 6 instances/kpr_d_star_large rac,kpr 3 kpr_campaign_d_star 3 large
}
# On in-/out-forests the comparison that matters is KPR against the
# specialized O(n log n) algorithms; HPaC and RaC are compared with KPR on
# general forests in campaigns B, C and D.
lane_e_in()  { run 8  instances/kpr_e_in  hipac,kpr 3 kpr_campaign_e_in 4; }
lane_e_out() { run 10 instances/kpr_e_out hopac,kpr 3 kpr_campaign_e_out 4; }

LANES=(b_dpath_dbinary c_low c_high d_star e_in e_out)

if [ $# -eq 1 ]; then "lane_$1"; exit 0; fi

prepare
echo "=== launching ${#LANES[@]} lanes ==="
: > "${LOGDIR}/kpr_pids_${STAMP}.txt"
for name in "${LANES[@]}"; do
  "lane_${name}" > "${LOGDIR}/kpr_${name}_${STAMP}.log" 2>&1 &
  echo "$! ${name}" >> "${LOGDIR}/kpr_pids_${STAMP}.txt"
  echo "lane ${name}: pid $!"
done
fail=0
while read -r pid name; do
  if wait "${pid}"; then echo "lane ${name}: OK"; else echo "lane ${name}: FAILED"; fail=1; fi
done < "${LOGDIR}/kpr_pids_${STAMP}.txt"
echo "=== KPR campaigns finished: $(date -u +%FT%TZ), fail=${fail} ==="
exit "${fail}"
