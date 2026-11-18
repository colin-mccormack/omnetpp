# Honours Project

## Author

Colin McCormack, Carleton University

## WSL setup

### Simplified
```powershell
opp_env
```

```sh
cd ~/default_workspace/workspace
opp_env shell omnetpp-latest
cd ../omnetpp
omnetpp
```

### Detailed

The original Windows shortcut below opens the WSL distribution named
`opp_env` at your Linux home directory. If your distribution has another name,
check it with `wsl -l -v` and substitute that name:

```powershell
wsl -d opp_env --cd ~
```

The old notes used `latest`, which can select different software later. For
this project, keep the installed versions at OMNeT++ 6.4.0 and INET 4.6.0:

```sh
cd ~/default_workspace/workspace
opp_env install omnetpp-6.4.0
opp_env install inet-4.6.0
cd omnetpp
opp_env run inet-4.6.0 -c omnetpp
```

The last command opens the OMNeT++ IDE from the pinned environment. Your WSL
Ubuntu 26.04 uses WSLg, so run it in the WSL terminal and leave `DISPLAY` and
`WAYLAND_DISPLAY` as WSL sets them. From the IDE, open this project and launch
the simulation with Qtenv.

## Integrated terminal build

For the existing installation, this is the terminal build command used by the
project. It builds the local model in debug mode with the pinned INET
environment. Generate the INET-aware Makefile, then build:

```sh
cd ~/default_workspace/workspace/omnetpp
opp_env run inet-4.6.0 -c 'cd src && opp_makemake -f --deep -KINET_4_6_0_PROJ=../../inet-4.6.0 -DINET_IMPORT -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg'
opp_env run inet-4.6.0 -c 'make -C src MODE=debug -j2'
```

The earlier generic commands are kept here for reference:

```sh
cd /home/opp_env/default_workspace/workspace/omnetpp
source /home/opp_env/default_workspace/workspace/omnetpp-6.4.0/setenv
command -v opp_makemake
make makefiles
make
```

They activate a particular local OMNeT++ install and regenerate the model's
Makefile. For this INET project, use the pinned command above: regenerating the
Makefile without the INET include and library paths can leave the build
misconfigured.

## Docker and result files

Docker is for Cmdenv runs; WSL is where Qtenv runs. The image contains the
pinned OMNeT++ and INET toolchain. The launcher mounts the current project and
builds it before each run, so changes to C++/MSG, NED, INI, and newly added
simulation directories are picked up without rebuilding the image. Build the
image once (or when changing the toolchain/dependencies), then run a
configuration with:

```sh
docker build -t harbour-protection:6.4.0 .
./scripts/run-docker.sh HarbourProtection/omnetpp.ini HarbourClear 0
```

Pass any INI file (relative to `simulations`), configuration name, and run
number when needed. New simulations that use the pinned OMNeT++ 6.4.0 and
INET 4.6.0 dependencies can use the same launcher. For the mobile scenario, use
`./scripts/run-docker.sh AntiSubmarine/omnetpp.ini AntiSubmarineMobileReporting 0`.

Docker results, including `cmdenv.log`, `.sca`, and `.vec` files, are written
under `simulations/Results/<Scenario>/<Config>-Run<run>/`. WSL result locations
and the full Qtenv launch command are in [docs/RUNNING.md](docs/RUNNING.md), under
“Qtenv in WSL” and “Finding and comparing results.”

The old quick-start commands were:

```sh
opp_env install inet-latest
opp_env shell omnetpp-latest
omnetpp
```

They install/select moving `latest` versions. Keep them only as historical
notes; use the pinned commands above when reproducing this project's results.
