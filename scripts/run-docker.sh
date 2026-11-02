#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
config="${1:-AcousticBattery}"
run="${2:-0}"
result_dir="${project_dir}/simulations/HarborProtection/results/docker/${config}-run${run}"

mkdir -p "$result_dir"

docker run --rm \
  --user "$(id -u):$(id -g)" \
  -e HOME=/tmp \
  -e SIM_CONFIG="$config" \
  -e SIM_RUN="$run" \
  -v "$project_dir:/workspace/omnetpp" \
  -w /workspace/omnetpp \
  harbor-protection:6.4.0 bash -lc '
    set -e
    cd src
    opp_makemake -f --deep -KINET_4_6_0_PROJ=/opt/inet-4.6.0 -DINET_IMPORT \
      -I/opt/inet-4.6.0/src -L/opt/inet-4.6.0/src -lINET
    make MODE=release -j2
    cd ../simulations
    result="/workspace/omnetpp/simulations/HarborProtection/results/docker/${SIM_CONFIG}-run${SIM_RUN}"
    ../src/omnetpp -u Cmdenv -n .:../src:/opt/inet-4.6.0/src \
      -f HarborProtection/omnetpp.ini -c "$SIM_CONFIG" -r "$SIM_RUN" \
      --result-dir="$result" > "$result/cmdenv.log" 2>&1
  '

printf 'Results and Cmdenv log: %s\n' "$result_dir"
