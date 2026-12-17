#!/bin/bash
# Campaign E (official instances) for the December 2026 HIPaC/HOPaC.
#
# Instances: the official campaign E test beds, all 10 seeds (4,800 in-forests
# and 4,800 out-forests), from the v0.3.0 release assets instances_e_in.zip and
# instances_e_out.zip, extracted into instances/campaign_e_{in,out} and checked
# against instances/manifests/campaign_e_{in,out}.json.
#
# Protocol of the official campaign E: pcf_benchmark through run_benchmark.py,
# randomized algorithm order per repetition (shuffle seed 4), 3 repetitions,
# 300 s timeout, 8 GB memory ceiling. Each lane is pinned to one P-core.
#
#   new lanes: HIPaC (resp. HOPaC) and KPR of this commit, in the same
#              invocation (paired);
#   old lanes: HIPaC (resp. HOPaC) of the v0.4.0 data structures, from a
#              pcf_benchmark built at commit cc541c1 (path given as $1), same
#              instances, same protocol, run at the same time on other cores.
#
# Usage: tools/run_specialized_campaign.sh <old-pcf_benchmark>
# Output: results/raw_specialized/*.csv, logs in results/logs/specialized_*.
set -u
cd "$(dirname "$0")/.."
OLD_BIN=$1
BIN=build/pcf_benchmark
RUN="python3 tools/run_benchmark.py"
OUT=results/raw_specialized
LOGDIR=results/logs
STAMP=${PCF_STAMP:-$(date -u +%Y%m%d_%H%M)}
mkdir -p "${OUT}" "${LOGDIR}"

run() { # run <core> <binary> <instances-dir> <algorithms> <campaign-id> <tag>
  local core=$1 bin=$2 dir=$3 algs=$4 cid=$5 tag=$6
  local out=${OUT}/${cid}_${tag}_${algs//,/-}.csv
  echo "=== $(date -u +%FT%TZ) ${cid} [${tag}] :: ${algs} on ${dir} -> ${out} ==="
  taskset -c "${core}" ${RUN} --binary "${bin}" --instances "${dir}" --output "${out}" \
    --algorithms "${algs}" --repetitions 3 --campaign-id "${cid}" \
    --shuffle-seed 4 --timeout-seconds 300 --memory-limit-kib 8000000
}

prepare() {
  {
    echo "date_utc=$(date -u +%FT%TZ)"
    echo "git_commit=$(git rev-parse HEAD)"
    echo "git_status=$(git status --porcelain -uno | wc -l) modified tracked files (must be 0)"
    echo "old_binary=${OLD_BIN}"
    uname -a
    grep -m1 "model name" /proc/cpuinfo
    grep MemTotal /proc/meminfo
    gcc --version | head -1
    cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || true
  } | tee "${LOGDIR}/specialized_env_${STAMP}.log"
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
  local t
  for t in in out; do
    python3 tools/build_instance_manifest.py --instances instances/campaign_e_${t} \
      --verify instances/manifests/campaign_e_${t}.json || exit 1
  done
}

lane_new_in()  { run 0 "${BIN}"     instances/campaign_e_in  hipac,kpr specialized_campaign_e_in  new; }
lane_new_out() { run 2 "${BIN}"     instances/campaign_e_out hopac,kpr specialized_campaign_e_out new; }
lane_old_in()  { run 4 "${OLD_BIN}" instances/campaign_e_in  hipac     specialized_campaign_e_in  old_v040; }
lane_old_out() { run 6 "${OLD_BIN}" instances/campaign_e_out hopac     specialized_campaign_e_out old_v040; }
LANES=(new_in new_out old_in old_out)

prepare
pids=()
for name in "${LANES[@]}"; do
  "lane_${name}" > "${LOGDIR}/specialized_${name}_${STAMP}.log" 2>&1 &
  pids+=($!); echo "lane ${name}: pid $!"
done
fail=0
for i in "${!pids[@]}"; do
  if wait "${pids[$i]}"; then echo "lane ${LANES[$i]}: OK"; else echo "lane ${LANES[$i]}: FAILED"; fail=1; fi
done
exit ${fail}
