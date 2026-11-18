#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ini_file="${1:-HarbourProtection/omnetpp.ini}"
config="${2:-HarbourClear}"
run="${3:-0}"

if [[ $# -gt 3 || "$ini_file" = /* || "$ini_file" == *".."* || "$ini_file" != *.ini ]]; then
  printf 'Usage: %s [ini-file-relative-to-simulations [config [run]]]\n' "$0" >&2
  exit 2
fi
if [[ ! -f "$project_dir/simulations/$ini_file" ]]; then
  printf 'INI file not found: simulations/%s\n' "$ini_file" >&2
  exit 2
fi
if [[ ! "$run" =~ ^[0-9]+$ ]]; then
  printf 'Run number must be a non-negative integer: %s\n' "$run" >&2
  exit 2
fi
if [[ ! "$config" =~ ^[A-Za-z0-9_.-]+$ || "$config" == *..* ]]; then
  printf 'Configuration name contains unsupported characters: %s\n' "$config" >&2
  exit 2
fi

scenario_dir="${ini_file%/*}"
if [[ "$scenario_dir" == "$ini_file" ]]; then
  scenario_dir=General
fi
result_dir="${project_dir}/simulations/Results/${scenario_dir}/${config}-Run${run}"

mkdir -p "$result_dir"

docker run --rm \
  --user "$(id -u):$(id -g)" \
  -e HOME=/tmp \
  -e SIM_INI="$ini_file" \
  -e SIM_CONFIG="$config" \
  -e SIM_RUN="$run" \
  -v "$project_dir:/workspace/omnetpp" \
  -v "$result_dir:/results" \
  harbour-protection:6.4.0 bash -lc '
    set -e
    source /opt/omnetpp/setenv
    cd /workspace/omnetpp
    cd src
    opp_makemake -f --deep -KINET_4_6_0_PROJ=/opt/inet-4.6.0 -DINET_IMPORT \
      -I/opt/inet-4.6.0/src -L/opt/inet-4.6.0/src -lINET
    make MODE=release -j2
    cd ..
    src/omnetpp -u Cmdenv -n simulations:src:/opt/inet-4.6.0/src \
      -f "simulations/$SIM_INI" -c "$SIM_CONFIG" -r "$SIM_RUN" \
      --result-dir=/results > /results/cmdenv.log 2>&1
  '

printf 'Results and Cmdenv log: %s\n' "$result_dir"
