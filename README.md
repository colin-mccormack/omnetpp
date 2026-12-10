# Acoustic network simulation

This repository contains three OMNeT++ scenarios: HarbourProtection,
AntiSubmarine, and ArcticSurveillance. The supported environment is OMNeT++
6.4.0 with INET 4.6.0 under WSL. Keep the checkout on the WSL Linux
filesystem. The Dockerfile uses an older OMNeT++ release and is not a supported
build or run environment for this project.

Project author: Colin McCormack, Carleton University.

## Install the pinned environment

Run these commands in WSL if the required versions are not already installed:

```sh
opp_env install omnetpp-6.4.0
opp_env install inet-4.6.0
```

## Start the IDE

From the WSL terminal:

```sh
cd ~/default_workspace/workspace/omnetpp
opp_env run inet-4.6.0 -c omnetpp
```

Open this project in the IDE. Leave the WSLg `DISPLAY` and
`WAYLAND_DISPLAY` values unchanged when launching Qtenv.

## Build and run

Use Release for scenario runs and Debug when debugging model code. Build the
project from its root with the active IDE configuration set to Release:

```sh
opp_env run inet-4.6.0 -c 'make MODE=release -j2'
```

For run-configuration setup, INET rebuild instructions, and Cmdenv/Qtenv
commands, see [Running the scenarios](docs/RUNNING.md). Use the scenario
configuration documented in the matching page:

- [HarbourProtection](docs/ACOUSTIC_BATTERY_NETWORK.md)
- [AntiSubmarine](docs/ANTISUBMARINE_SCENARIO.md)
- [ArcticSurveillance](docs/ARCTIC_SURVEILLANCE_SCENARIO.md)

Scenario output belongs under `simulations/Results/` or a scenario-specific
results directory and should not be committed.
