# Running the model

This project uses OMNeT++ 6.4.0 and INET 4.6.0. Keep the project on the WSL
Linux filesystem (for example, under `~/default_workspace/workspace`) when
building or running it.

## Qtenv in WSL

Your desktop path is Ubuntu 26.04 on WSL 3 with WSLg. WSLg sets the
`DISPLAY` and `WAYLAND_DISPLAY` variables; leave them as WSL sets them. In a
WSL terminal, go to the project and start the pinned environment:

```sh
cd ~/default_workspace/workspace/omnetpp
mkdir -p simulations/Results/HarbourProtection/HarbourClear-Run0
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp -u Qtenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c HarbourClear -r 0 --result-dir=Results/HarbourProtection/HarbourClear-Run0'
```

Choose a different named configuration after `-c` to run another experiment.
Qtenv is interactive; use the Run and Stop controls in its window. Results are
written to `simulations/Results/HarbourProtection/HarbourClear-Run0/`.
Use the matching `<Config>-Run<run>` directory for other runs.

For the AntiSubmarine baseline in Qtenv, select its INI and configuration:

```sh
mkdir -p simulations/Results/AntiSubmarine/AntiSubmarineMobileReporting-Run0
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp -u Qtenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineMobileReporting -r 0 --result-dir=Results/AntiSubmarine/AntiSubmarineMobileReporting-Run0'
```

This scenario uses the same shared acoustic medium settings as HarbourProtection
through `simulations/omnetpp.ini`; the scenario INI supplies its own 30% packet
error probability and mobile topology/workload.

The `-f` option chooses the scenario INI, and `-c` chooses a named experiment
inside that INI. Qtenv opens with the selected model; press **Run** in the
window to start the simulation. To try another configuration, stop Qtenv and
launch it again with a different `-f` or `-c` value.

## Docker Cmdenv

The image builds the official OMNeT++ 6.4.0 core release, INET 4.6.0, and the
project source. Build it from the project root:

```sh
docker build -t harbour-protection:6.4.0 .
```

Run a configuration in Cmdenv. This example uses `HarbourClear`, run 0:

```sh
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourClear 0
```

Choose the scenario at launch by passing three arguments to the script:
`<ini-file-relative-to-simulations> <configuration-name> <run-number>`.
For the mobile scenario, use:

```sh
./scripts/run-docker.sh AntiSubmarine/omnetpp.ini AntiSubmarineMobileReporting 0
```

For HarbourProtection, choose its INI and a configuration defined there:

```sh
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourClear 0
```

The image contains a source snapshot. You can switch between the scenarios and
their existing configurations by changing those arguments without rebuilding
the image. Rebuild after editing source, NED, message, or INI files.

The Harbour configuration declares seed `12345`; the mobile configuration
declares seeds `12345` and `12346`. Keep the INI file, configuration name, and
run number the same when comparing WSL and Docker. The image contains the
selected source snapshot, so a run does not depend on the host's OMNeT++ or
INET installation.

## Finding and comparing results

Both run methods produce OMNeT++ scalar (`.sca`) and vector (`.vec`) files.
Cmdenv's captured output is `cmdenv.log`; Qtenv shows its log in the window, and
the optional `--result-dir` keeps its `.sca` and `.vec` files on disk. Docker
results go to `simulations/Results/<Scenario>/<Config>-Run<run>/`, the same
directory structure used by Qtenv. `cmdenv.log`, `.sca`, and `.vec` files are
kept together for each run.
The example paths are ignored by Git so raw results stay local. Copy the
directory you want to keep or share it with the project revision and INI file.

Compare the same configuration, run number, seed settings, and model revision.
Stochastic values should follow the same seeded run; small floating-point or
toolchain-dependent differences can occur across platforms. This makes the
inputs and raw outputs available for comparison; it does not claim that the
container has been validated until its build and a reference run succeed.

## Version notes

The Docker image tag pins OMNeT++ 6.4.0. The INET source is checked out at
`v4.6.0`. INET's current compatibility list does not include 6.4.0 for the
4.6.0 release; `opp_env` added this pairing later, and the project records
successful local builds and runs with it. Keep this pair to reproduce the
current WSL environment. The Dockerfile uses the official OMNeT++ 6.4.0 core
archive and verifies its published SHA-256 because the 6.4.0 GHCR tag referenced
by the release page is currently unavailable from the registry.

References checked 2026-11-07: [OMNeT++ 6.4.0 download and container
instructions](https://omnetpp.org/download-items/omnetpp/omnetpp-640.html),
[INET compatibility list](https://inet.omnetpp.org/Download.html), and
[`opp_env` release notes](https://github.com/omnetpp/opp_env/releases).
