#!/bin/bash
# December 2026 campaign for the new HIPaC/HOPaC/HPaC implementations, on the
# official instances (v0.3.0 release assets, checked against
# instances/manifests/*.json).
#
#   E (in/out-forests, 4,800 + 4,800): HIPaC, HIPaC-local, KPR (resp. HOPaC,
#     HOPaC-local, KPR) of this commit, paired in the same invocation;
#     3 repetitions, shuffle seed 4 (official campaign E protocol).
#   B (2,400, 11 repetitions, seed 1), C (2,400, 3 repetitions, seed 2),
#   D path/binary/star (600 each, 3 repetitions, seed 3): HPaC, HPaC-PD and
#     KPR of this commit, paired. On stars HPaC runs only up to n = 20,000
#     (Theta(n^2) there, as in the official campaign D); HPaC-PD and KPR run
#     on all star sizes.
#   old lanes: the v0.4.0 implementations (pcf_benchmark built at commit
#     cc541c1, path given as $1) on the same instances, same protocol, at the
#     same time on other cores: HIPaC on E-in, HOPaC on E-out, HPaC on B, C,
#     D (stars up to n = 20,000).
# Common protocol: pcf_benchmark through run_benchmark.py, 300 s timeout,
# 8 GB memory ceiling, every lane pinned to one P-core.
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
STAR_SMALL=instances/campaign_d_star_upto20000
mkdir -p "${OUT}" "${LOGDIR}"

run() { # run <core> <binary> <instances-dir> <algorithms> <reps> <seed> <campaign-id> <tag>
  local core=$1 bin=$2 dir=$3 algs=$4 reps=$5 seed=$6 cid=$7 tag=$8
  local out=${OUT}/${cid}_${tag}_${algs//,/-}.csv
  echo "=== $(date -u +%FT%TZ) ${cid} [${tag}] :: ${algs} x${reps} on ${dir} -> ${out} ==="
  taskset -c "${core}" ${RUN} --binary "${bin}" --instances "${dir}" --output "${out}" \
    --algorithms "${algs}" --repetitions "${reps}" --campaign-id "${cid}" \
    --shuffle-seed "${seed}" --timeout-seconds 300 --memory-limit-kib 8000000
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
  local set
  for set in campaign_e_in campaign_e_out campaign_b campaign_c campaign_d_path campaign_d_binary campaign_d_star; do
    python3 tools/build_instance_manifest.py --instances instances/${set} \
      --verify instances/manifests/${set}.json || { echo "manifest check failed: ${set}" >&2; exit 1; }
    echo "manifest ok: ${set}"
  done
  rm -rf "${STAR_SMALL}"
  mkdir -p "${STAR_SMALL}"
  local n
  for n in 100 200 500 1000 2000 5000 10000 20000; do
    find instances/campaign_d_star -name "star_n${n}_*" -exec ln -sf "$(pwd)/{}" "${STAR_SMALL}/" \;
  done
  echo "star subset (n <= 20000): $(ls "${STAR_SMALL}" | wc -l) instances"
}

lane_e_in()  { run 0 "${BIN}" instances/campaign_e_in  hipac,hipac_local,kpr 3 4 specialized_campaign_e_in  new; }
lane_e_out() { run 2 "${BIN}" instances/campaign_e_out hopac,hopac_local,kpr 3 4 specialized_campaign_e_out new; }
lane_old_e() {
  run 4 "${OLD_BIN}" instances/campaign_e_in  hipac 3 4 specialized_campaign_e_in  old_v040
  run 4 "${OLD_BIN}" instances/campaign_e_out hopac 3 4 specialized_campaign_e_out old_v040
}
lane_old_hpac() {
  run 6 "${OLD_BIN}" instances/campaign_b        hpac 11 1 specialized_campaign_b        old_v040
  run 6 "${OLD_BIN}" instances/campaign_c        hpac 3  2 specialized_campaign_c        old_v040
  run 6 "${OLD_BIN}" instances/campaign_d_path   hpac 3  3 specialized_campaign_d_path   old_v040
  run 6 "${OLD_BIN}" instances/campaign_d_binary hpac 3  3 specialized_campaign_d_binary old_v040
  run 6 "${OLD_BIN}" "${STAR_SMALL}"             hpac 3  3 specialized_campaign_d_star   old_v040
}
lane_bc() {
  run 8 "${BIN}" instances/campaign_b hpac,hpac_pd,kpr 11 1 specialized_campaign_b new
  run 8 "${BIN}" instances/campaign_c hpac,hpac_pd,kpr 3  2 specialized_campaign_c new
}
lane_d() {
  run 10 "${BIN}" instances/campaign_d_path   hpac,hpac_pd,kpr 3 3 specialized_campaign_d_path   new
  run 10 "${BIN}" instances/campaign_d_binary hpac,hpac_pd,kpr 3 3 specialized_campaign_d_binary new
  run 10 "${BIN}" instances/campaign_d_star   hpac_pd,kpr      3 3 specialized_campaign_d_star   new
  run 10 "${BIN}" "${STAR_SMALL}"             hpac             3 3 specialized_campaign_d_star   new
}
LANES=(e_in e_out old_e old_hpac bc d)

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
