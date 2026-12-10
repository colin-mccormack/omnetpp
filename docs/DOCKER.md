# Cmdenv runs with Docker

This is a Cmdenv-only container path. It builds OMNeT++ 6.4.0 Core on Ubuntu
24.04, with Qtenv and OpenSceneGraph disabled, then builds INET 4.6.0. Use the
local WSL installation for Qtenv or IDE work.

## Build the image

From the repository root, with Docker Engine available:

```sh
docker build --pull -t omnetpp-project:6.4.0 .
```

The Dockerfile downloads the official OMNeT++ 6.4.0 Core archive, checks its
published SHA-256 digest, installs the no-GUI build dependencies, and builds
OMNeT++ and INET. Rebuild this image after changing the Dockerfile. Changes to
project source, NED, or INI files are picked up by the run script without
rebuilding the image.

## Smoke-test Cmdenv

Run a short, named configuration first:

```sh
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourBatteryPerRamp 0
```

This uses the HarbourProtection baseline time limit of 660 seconds. The script
builds the project in a temporary directory inside the container, runs
Cmdenv, and stores the outputs under:

```text
simulations/Results/HarbourProtection/HarbourBatteryPerRamp-Run0/
```

Check that the run completed and produced result files:

```sh
result_dir=simulations/Results/HarbourProtection/HarbourBatteryPerRamp-Run0
test -s "$result_dir/cmdenv.log"
test -s "$result_dir/HarbourBatteryPerRamp-#0.sca"
test -s "$result_dir/HarbourBatteryPerRamp-#0.vec"
test -s "$result_dir/terminal-messages.csv"
grep -E '^(run |attr configname |config sim-time-limit |config seed-0-mt |config seed-1-mt )' \
  "$result_dir/HarbourBatteryPerRamp-#0.sca"
```

The scalar metadata should identify `HarbourBatteryPerRamp`, run 0, and the
660-second limit. A nonzero script exit means the container build or simulation
failed; inspect `cmdenv.log` for the simulation error.

The source tree is mounted read-only by the runner. It does not replace the
host's generated `src/Makefile` or binaries. Only the selected result directory
is mounted writable. The runner refuses to reuse an existing output directory;
choose a fresh run number or move the previous output directory before
repeating a run.

## Run the three seven-day boat-present scenarios

Each command below runs run 0 with Cmdenv and writes to its own directory under
`simulations/Results/`:

```sh
./scripts/run-docker.sh AntiSubmarine/omnetpp.ini AntiSubmarineBoatPresent 0
./scripts/run-docker.sh ArcticSurveillance/omnetpp.ini ArcticSurveillanceBoatPresent 0
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourFerryOneWeekBoatPresent 0
```

Outputs are placed in:

```text
simulations/Results/AntiSubmarine/AntiSubmarineBoatPresent-Run0/
simulations/Results/ArcticSurveillance/ArcticSurveillanceBoatPresent-Run0/
simulations/Results/HarbourProtection/HarbourFerryOneWeekBoatPresent-Run0/
```

Each output directory contains the `.sca` results, a Cmdenv log, and the
terminal CSV. AntiSubmarine and HarbourProtection record vectors; Arctic's
configuration disables vector recording. The three seven-day runs can take
substantially longer than the smoke test.

## Version sources

Checked 2026-12-10:

- [OMNeT++ 6.4.0 download page](https://omnetpp.org/download/old.html): Core
  archive name and SHA-256 digest used by the Dockerfile.
- [OMNeT++ 6.4.0 `install.sh`](https://raw.githubusercontent.com/omnetpp/omnetpp/omnetpp-6.4.0/install.sh):
  `--no-gui`, `--no-build`, `-y`, and Ubuntu package installation behavior.
- [INET 4.6.0 source tag](https://github.com/inet-framework/inet/tree/v4.6.0):
  dependency source built in the image.
- [OMNeT++ 6.4 tutorial: running a simulation](https://docs.omnetpp.org/6.4/tutorials/tictoc/part2/)
  and [visualizing result files](https://docs.omnetpp.org/6.4/tutorials/tictoc/part6/):
  Cmdenv execution and `.sca`/`.vec` result handling.
