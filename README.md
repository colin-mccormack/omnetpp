# Network Simulations For Underwater Communications

This repository contains three OMNeT++ scenarios: HarbourProtection,
AntiSubmarine, and ArcticSurveillance. The local WSL baseline is OMNeT++
6.4.0 with INET 4.6.0. The Dockerfile builds the same versions as a
Cmdenv-only environment; it does not include Qtenv or the IDE. See
[Docker Cmdenv instructions](docs/DOCKER.md) for image build and run commands.
Keep the checkout on the WSL Linux filesystem for local IDE and Qtenv work.

## Author
Project author: Colin McCormack, Carleton University.
Contact: [LinkedIn](https://www.linkedin.com/in/colin-mccormack-1a4a54229/)

## Project Report
Please contact me directly for access to the full report. The report explains specific details on the environments represented in this project and the communication model as a whole. The report also includes summaries of results produced by the project.

## Customization and Future Work
For building a new scenario using the underwater acoustic model used by this project, customize an `omnetpp.ini` file with values specific to the scenario. Examples of values that can be customized include frequency, source power, message type, message interval, node positions, and many more. See `simulations/[SIMULATION NAME]/omnetpp.ini` for more details. 

## Simuation Environment

This project is designed for the WSL OMNeT++ GUI environment. 

### Prerequisities

Use the following guide to build the GUI environemnt used to run this project:

[OMNeT++ WSL opp_env Installation Guide](https://omnetpp.org/download/#omnetpp-650_windows)

### Install the pinned environment

Run these commands in WSL if the required versions are not already installed:

```sh
opp_env install omnetpp-6.4.0
opp_env install inet-4.6.0
```

### Start the IDE

From the WSL terminal:

```sh
opp_env shell omnetpp-latest
cd ~/default_workspace/workspace/omnetpp
omnetpp
```

Open this project in the IDE. Leave the WSLg `DISPLAY` and
`WAYLAND_DISPLAY` values unchanged when launching Qtenv.

### Build and run

Use 'Release' for scenario runs and 'Debug' when debugging model code. In the IDE right click the root of the project to build it. For running a configuration, right click a simulation `omnetpp.ini` file. Click 'Run As' then select 'Run Configurations' and make sure the build path is set to the correct location such as `/omnetpp/out/clang-release/src/omnetpp`. 

If you have a fresh project or have recently run Clean Project you will need to rebuild INET. For rebuilding INET:

```sh
opp_env shell omnetpp
cd ~/default_workspace/workspace/inet-4.6.0
make MODE=<REPLACE WITH release OR debug> -j2
```

For run-configuration setup, INET rebuild instructions, and Cmdenv/Qtenv
commands, see [Running the scenarios](docs/RUNNING.md). Use the scenario
configuration documented in the matching page:

- [HarbourProtection](docs/ACOUSTIC_BATTERY_NETWORK.md)
- [AntiSubmarine](docs/ANTISUBMARINE_SCENARIO.md)
- [ArcticSurveillance](docs/ARCTIC_SURVEILLANCE_SCENARIO.md)

Scenario output belongs under `simulations/[SIMULATION NAME]/results/`.
