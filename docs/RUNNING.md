# Running the model

This project uses OMNeT++ 6.4.0 and INET 4.6.0. Keep the project on the WSL
Linux filesystem (for example, under `~/default_workspace/workspace`) when
building or running it.

## Qtenv in WSL

Your desktop path is Ubuntu 26.04 on WSL 3 with WSLg. WSLg sets the
`DISPLAY` and `WAYLAND_DISPLAY` variables; leave them as WSL sets them. In a
WSL terminal, go to the project and rebuild the debug executable after
changing source or NED files. This also ensures the custom acoustic path-loss
module is registered in the executable:

```sh
cd ~/default_workspace/workspace/omnetpp
opp_env run inet-4.6.0 -c 'cd src && make MODE=debug -j2'
```

Then start the pinned environment and open HarbourProtection in Qtenv:

```sh
cd ~/default_workspace/workspace/omnetpp
mkdir -p simulations/Results/HarbourProtection/HarbourClear-Run0
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Qtenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c HarbourClear -r 0 --result-dir=Results/HarbourProtection/HarbourClear-Run0'
```

Choose a different named configuration after `-c` to run another experiment.
Qtenv is interactive; use the Run and Stop controls in its window. Results are
written to `simulations/Results/HarbourProtection/HarbourClear-Run0/`.
Use the matching `<Config>-Run<run>` directory for other runs.

For the AntiSubmarine baseline in Qtenv, select its INI and configuration:

```sh
mkdir -p simulations/Results/AntiSubmarine/AntiSubmarineMobileReporting-Run0
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Qtenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineMobileReporting -r 0 --result-dir=Results/AntiSubmarine/AntiSubmarineMobileReporting-Run0'
```

This scenario uses the same shared acoustic medium settings as HarbourProtection
through `simulations/omnetpp.ini`; the scenario INI supplies its own 30% packet
error probability and mobile topology/workload.

The `-f` option chooses the scenario INI, and `-c` chooses a named experiment
inside that INI. Qtenv opens with the selected model; press **Run** in the
window to start the simulation. To try another configuration, stop Qtenv and
launch it again with a different `-f` or `-c` value.

## Docker Cmdenv

The image builds the official OMNeT++ 6.4.0 core release and INET 4.6.0. Build
the toolchain image once from the project root:

```sh
docker build -t harbour-protection:6.4.0 .
```

Run a configuration in Cmdenv. This example uses `HarbourClear`, run 0:

```sh
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourClear 0
```

The launcher mounts the current project into the container and compiles its
current sources before every run. It therefore picks up source, message, NED,
and INI changes, including new simulation directories, without rebuilding the
image. Add new INI files under `simulations/` and pass their path relative to
that directory. This assumes the simulation uses the pinned OMNeT++ and INET
versions already installed in the image; adding a different framework or
external library requires adding that dependency to the image.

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

The ferry demonstration uses the same launcher and the included route file:

```sh
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourFerry90MinuteDemo 0
```

The ferry mobility resolves its trace relative to the scenario INI file, so it
works regardless of whether the process starts in the project root or the
`simulations` directory. The full-schedule configurations still require
`simulations/HarbourProtection/ferry-route.bm` to be supplied.

The Harbour configuration declares seed `12345`; the mobile configuration
declares seeds `12345` and `12346`. Keep the INI file, configuration name, and
run number the same when comparing WSL and Docker. The image supplies the
toolchain, so a run does not depend on the host's OMNeT++ or
INET installation.

## Finding and comparing results

Both run methods produce OMNeT++ scalar (`.sca`) and vector (`.vec`) files.
Cmdenv's captured output is `cmdenv.log`; Qtenv shows its log in the window, and
the optional `--result-dir` keeps its `.sca` and `.vec` files on disk. Docker
results go to `simulations/Results/<Scenario>/<Config>-Run<run>/`, the same
directory structure used by Qtenv. `cmdenv.log`, `.sca`, and `.vec` files are
kept together for each run.
AntiSubmarine also writes `<Config>-<run>-packet-hops.csv` into the same
result directory. Each row captures one app-level send or receive copy and the
complete modeled status payload as hex. The corresponding `PACKET_HOP` line is
available in Cmdenv output, Qtenv's **Log** view, and Docker's `cmdenv.log`.
The AntiSubmarine Ethernet terminal writes accepted reports to
`terminal-messages.csv` with
decoded fields and full payload hex; its `TERMINAL_MESSAGE` line appears in the
same log views. AntiSubmarine sets `cmdenv-express-mode = false` and the
Cmdenv log level to `info` so those `EV_INFO` lines are visible. In Qtenv,
start the simulation and open the **Log** view (or right-click a module and
choose **Component log**) to follow them.
For the default AntiSubmarine run, inspect
`simulations/Results/AntiSubmarine/AntiSubmarineMobileReporting-Run0/AntiSubmarineMobileReporting-0-packet-hops.csv`.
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
