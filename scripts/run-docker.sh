#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ $# -ne 3 ]]; then
  printf 'Usage: %s <ini-file-relative-to-simulations> <config> <run>\n' "$0" >&2
  exit 2
fi

ini_file="$1"
config="$2"
run="$3"

if [[ "$ini_file" = /* || "$ini_file" == *".."* || "$ini_file" != *.ini ]]; then
  printf 'INI path must be relative to simulations and end in .ini: %s\n' "$ini_file" >&2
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
if ! command -v docker >/dev/null 2>&1; then
  printf 'Docker CLI was not found. Install or enable Docker before running this script.\n' >&2
  exit 2
fi
if ! docker info >/dev/null 2>&1; then
  printf 'Docker Engine is not reachable. Start the Docker service or enable Docker Desktop WSL integration.\n' >&2
  exit 2
fi
if ! docker image inspect omnetpp-project:6.4.0 >/dev/null 2>&1; then
  printf 'Image omnetpp-project:6.4.0 is unavailable. Build it with: docker build --pull -t omnetpp-project:6.4.0 .\n' >&2
  exit 2
fi

scenario_dir="${ini_file%/*}"
if [[ "$scenario_dir" == "$ini_file" ]]; then
  scenario_dir=General
fi
result_dir="${project_dir}/simulations/Results/${scenario_dir}/${config}-Run${run}"

if [[ -e "$result_dir" ]]; then
  printf 'Result directory already exists; refusing to overwrite it: %s\n' "$result_dir" >&2
  printf 'Choose a fresh run number or move the existing directory first.\n' >&2
  exit 2
fi

mkdir -p "$result_dir"

docker run --rm \
  --user "$(id -u):$(id -g)" \
  -e HOME=/tmp \
  -e SIM_INI="$ini_file" \
  -e SIM_CONFIG="$config" \
  -e SIM_RUN="$run" \
  -v "$project_dir:/workspace/omnetpp:ro" \
  -v "$result_dir:/results" \
  omnetpp-project:6.4.0 bash -lc '
    set -euo pipefail
    source /opt/omnetpp/setenv
    mkdir -p /tmp/omnetpp-build
    cd /workspace/omnetpp
    find src simulations \
      -type d \( -name "results" -o -name "Results" \) -prune -o \
      -type f ! -name "*.o" ! -name "*.d" ! -name "*_m.cc" ! -name "*_m.h" \
      ! -path "src/Makefile" ! -path "src/omnetpp" ! -path "src/omnetpp_dbg" -print0 \
      | tar --null -T - -cf - \
      | tar -C /tmp/omnetpp-build -xf -
    cd /tmp/omnetpp-build/src
    opp_makemake -f --deep -o omnetpp -KINET_4_6_0_PROJ=/opt/inet-4.6.0 -DINET_IMPORT \
      -I/opt/inet-4.6.0/src -L/opt/inet-4.6.0/src -lINET
    make MODE=release -j2
    cd /tmp/omnetpp-build
    src/omnetpp -u Cmdenv -n simulations:src:/opt/inet-4.6.0/src \
      -f "simulations/$SIM_INI" -c "$SIM_CONFIG" -r "$SIM_RUN" \
      --result-dir=/results > /results/cmdenv.log 2>&1
  '

printf 'Results and Cmdenv log: %s\n' "$result_dir"
