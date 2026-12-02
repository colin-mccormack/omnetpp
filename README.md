# Honours Project

## Author

Colin McCormack, Carleton University

## WSL setup

### Simplified
```powershell
opp_env
```

```sh
cd ~/default_workspace/workspace/omnetpp
opp_env run inet-4.6.0 -c omnetpp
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

The Makefile generation command includes the INET include and library paths;
preserve those options when regenerating it.

## Running scenarios and result files

Use the WSL execution steps in [docs/RUNNING.md](docs/RUNNING.md) for Cmdenv
and Qtenv. The Dockerfile pins a different OMNeT++ version and is not a
validated environment for this project baseline.

Run output belongs under `simulations/Results/` and should not be committed.
