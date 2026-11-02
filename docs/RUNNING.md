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
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp -u Qtenv -n .:../src:../../inet-4.6.0/src -f HarborProtection/omnetpp.ini -c AcousticBattery -r 0'
```

Choose a different named configuration after `-c` to run another experiment.
Qtenv is interactive; use the Run and Stop controls in its window. To keep
results in a known place, create a directory first and add, for example,
`--result-dir=HarborProtection/results/wsl/AcousticBattery-run0` to the command
after `-r 0`.

## Docker Cmdenv

Docker uses the official OMNeT++ 6.4.0 command-line image and builds INET 4.6.0
into it. Build the image from the project root once:

```sh
docker build -t harbor-protection:6.4.0 .
```

Then build the project and run a configuration in Cmdenv. This example uses
`AcousticBattery`, run 0, and writes the log, scalar file, and vector file to a
host directory:

```sh
./scripts/run-docker.sh AcousticBattery 0
```

Pass a different configuration name and run number to run another case. The
configuration file declares the seed (`seed-0-mt = 12345` in the current
baseline); keep the INI file, configuration name, and run number the same when
comparing WSL and Docker.

## Finding and comparing results

Both run methods produce OMNeT++ scalar (`.sca`) and vector (`.vec`) files.
Cmdenv's captured output is `cmdenv.log`; Qtenv shows its log in the window, and
the optional `--result-dir` keeps its `.sca` and `.vec` files on disk. The
example paths above are ignored by Git so the raw results stay local. Copy the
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
current WSL environment.

References checked 2026-11-01: [OMNeT++ 6.4.0 download and container
instructions](https://omnetpp.org/download-items/omnetpp/omnetpp-640.html),
[INET compatibility list](https://inet.omnetpp.org/Download.html), and
[`opp_env` release notes](https://github.com/omnetpp/opp_env/releases).
