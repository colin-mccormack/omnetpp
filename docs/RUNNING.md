# Running the scenarios

The supported local baseline is OMNeT++ 6.4.0 with INET 4.6.0 under WSL. Keep
the project on the WSL Linux filesystem. The Dockerfile pins a different
OMNeT++ environment and is not a validated execution path for this baseline.

## Build

From the repository root, rebuild after changing C++, NED, or message files:

```sh
opp_env run inet-4.6.0 -c 'cd src && make MODE=debug -j2'
```

## Run in Cmdenv

Run from `simulations` and select one scenario INI and one named configuration.
The three scenario INIs are `AntiSubmarine/omnetpp.ini`,
`ArcticSurveillance/omnetpp.ini`, and `HarbourProtection/omnetpp.ini`. Each
defines a `General` baseline and may define named variants. For example:

```sh
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f ArcticSurveillance/omnetpp.ini -c General -r 0 --result-dir=Results/ArcticSurveillance/General-Run0'
```

Replace the INI path, configuration name, run number, and result directory for
the scenario being run. Keep the same INI, configuration, run number, and
model revision when comparing results.

## Run in Qtenv

Use the same command and options, replacing `-u Cmdenv` with `-u Qtenv`. WSLg
sets `DISPLAY` and `WAYLAND_DISPLAY`; leave those values unchanged. Qtenv opens
the selected network for interactive inspection and execution.

## Shared and scenario-specific settings

All scenario INIs include `simulations/omnetpp.ini`. It holds the shared RNG
count and seed values and shared acoustic-medium defaults. A scenario may
override medium settings when its modeled channel differs. Such overrides
must be described in the scenario documentation.

No shared `repeat` count is set yet; run 0 is the documented example. Do not
compare stochastic results without recording the repetition/run number and
each scenario's RNG mapping. ArcticSurveillance intentionally disables vector
recording; AntiSubmarine and HarbourProtection currently retain vectors.

## Results

Use a result directory of the form
`simulations/Results/<Scenario>/<Config>-Run<run>/`. Keep the `.sca`, `.vec`,
console log, and scenario CSV outputs together when retaining a run. Do not
commit generated result files. Record the exact command, configuration,
run/repetition number, seeds, stop condition, and verification outcome in the
scenario record.

## Version-matched references

Accessed 2026-11-27:

- [OMNeT++ 6.4 Simulation Manual: configuring simulations and RNGs](https://docs.omnetpp.org/6.4/manual/index)
- [INET 4.6.0 documentation](https://inet.omnetpp.org/docs/)
