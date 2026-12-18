#!/usr/bin/env bash
# Paired static-PaC campaign (December 2026): static PaC and KPR on the same
# reduced official test beds as the KPR campaign (tools/run_kpr_campaigns.sh:
# campaigns B, C, D and E, every size, density, coefficient family and
# topology, seeds 0-2 of 10), in the SAME pcf_benchmark invocation, with the
# repetitions, shuffle seeds, timeout and memory ceiling of the official
# campaigns. The instance folders instances/kpr_* are those of the KPR
# campaign; each file is checked against the sha256 in instances/manifests.
#
# Six lanes run in parallel, each pinned to one physical P-core. Raw CSVs go
# to results/raw_static_pac/, logs to results/logs/static_pac_<lane>_<stamp>.log.
#
# Usage: tools/run_static_pac_campaigns.sh            (all lanes)
#        tools/run_static_pac_campaigns.sh <lane>      (one lane, in the foreground)
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=build/pcf_benchmark
RUN="python3 tools/run_benchmark.py"
MEM_LIMIT_KIB=8000000
TIMEOUT_S=300
OUT=results/raw_static_pac
LOGDIR=results/logs
STAMP=${PCF_STAMP:-$(date -u +%Y%m%d_%H%M)}
ALGS=static_pac,kpr
mkdir -p "${OUT}" "${LOGDIR}"

run() { # run <core> <instances-dir> <repetitions> <campaign-id> <shuffle-seed> [tag]
  local core=$1 dir=$2 reps=$3 cid=$4 seed=$5 tag=${6:-}
  local out=${OUT}/${cid}${tag:+_${tag}}_${ALGS//,/-}.csv
  echo "=== $(date -u +%FT%TZ) ${cid}${tag:+ [${tag}]} :: ${ALGS} (${reps} reps) on ${dir} -> ${out} ==="
  taskset -c "${core}" ${RUN} --binary "${BIN}" --instances "${dir}" --output "${out}" \
    --algorithms "${ALGS}" --repetitions "${reps}" --campaign-id "${cid}" \
    --shuffle-seed "${seed}" --timeout-seconds "${TIMEOUT_S}" --memory-limit-kib "${MEM_LIMIT_KIB}"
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
  } | tee "${LOGDIR}/static_pac_env_${STAMP}.log"
  if [ "$(git status --porcelain -uno | wc -l)" -ne 0 ]; then
    echo "refusing to start: tracked files are modified" >&2; exit 1
  fi
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
  cmake --build build -j > /dev/null
  local embedded head_short
  embedded=$(./build/pcf_benchmark --instance instances/mixed_tree.pcf --algorithms static_pac \
               --repetitions 1 --campaign-id hashcheck 2>/dev/null | tail -1 | cut -d, -f11)
  head_short=$(git rev-parse --short=12 HEAD)
  if [ "${embedded}" != "${head_short}" ]; then
    echo "refusing to start: pcf_benchmark embeds ${embedded}, HEAD is ${head_short}" >&2; exit 1
  fi
  ./build/pcf_tests
  for d in kpr_b kpr_c_low kpr_c_high kpr_d_path kpr_d_binary kpr_d_star kpr_e_in kpr_e_out; do
    [ -d "instances/${d}" ] || { echo "missing instances/${d}: run tools/run_kpr_campaigns.sh first" >&2; exit 1; }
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
        if manifest.get(f.name) != hashlib.sha256(f.read_bytes()).hexdigest():
            print(f"MISMATCH {f}", file=sys.stderr); bad += 1
    print(f"{sub}: {len(files)} instances checked")
sys.exit(1 if bad else 0)
PY
}

lane_b_dpath_dbinary() {
  run 0 instances/kpr_b 11 static_pac_campaign_b 1
  run 0 instances/kpr_d_path 3 static_pac_campaign_d_path 3
  run 0 instances/kpr_d_binary 3 static_pac_campaign_d_binary 3
}
lane_c_low()  { run 2 instances/kpr_c_low  3 static_pac_campaign_c 2 low; }
lane_c_high() { run 4 instances/kpr_c_high 3 static_pac_campaign_c 2 high; }
lane_d_star() { run 6 instances/kpr_d_star 3 static_pac_campaign_d_star 3; }
lane_e_in()   { run 8  instances/kpr_e_in  3 static_pac_campaign_e_in 4; }
lane_e_out()  { run 10 instances/kpr_e_out 3 static_pac_campaign_e_out 4; }

LANES=(b_dpath_dbinary c_low c_high d_star e_in e_out)

if [ $# -eq 1 ]; then "lane_$1"; exit 0; fi

prepare
echo "=== launching ${#LANES[@]} lanes ==="
: > "${LOGDIR}/static_pac_pids_${STAMP}.txt"
for name in "${LANES[@]}"; do
  "lane_${name}" > "${LOGDIR}/static_pac_${name}_${STAMP}.log" 2>&1 &
  echo "$! ${name}" >> "${LOGDIR}/static_pac_pids_${STAMP}.txt"
  echo "lane ${name}: pid $!"
done
fail=0
while read -r pid name; do
  if wait "${pid}"; then echo "lane ${name}: OK"; else echo "lane ${name}: FAILED"; fail=1; fi
done < "${LOGDIR}/static_pac_pids_${STAMP}.txt"
echo "=== static PaC campaigns finished: $(date -u +%FT%TZ), fail=${fail} ==="
exit "${fail}"
