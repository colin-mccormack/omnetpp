# Shared passive boat detection

## Model behavior

All detectors use the common `PassiveAcousticDetector`. It samples one-second
windows, requires at least 500 ms of packetless signal presence, applies the
configured 10 nW disturbance threshold, and emits one local check every 30 s.
`boatDetected` records the per-window local decision; `acousticDetections`
counts positive windows. Reports are scenario-specific. Packet PER is applied
only when an acoustic packet reaches a receiver and never changes a detector's
local decision.

| Result | Producer and event boundary | Formula / unit | Recording |
| --- | --- | --- | --- |
| `acousticNoiseSamples` | Shared detector, each completed 1 s window | One sample; count | Scalar count |
| `boatDetected` | Shared detector, each completed 1 s window | 1 if packetless disturbance power is at least 10 nW and signal-present time is at least 0.5 s; otherwise 0 | Boolean vector |
| `acousticDetections` | Shared detector, each positive window | One increment per positive window; detections | Scalar count |
| `acousticDisturbancePowerDbm` | Shared detector, each completed 1 s window | `10 log10(mean(background + packetless signal power) / 1 mW)`; dBm | Vector |
| `acousticSignalPresentSeconds` | Shared detector, each completed 1 s window | Duration with packetless signal active; seconds | Vector |
| `detectionReportsReceivedAtTerminal` (Arctic) | Terminal, each unique detector report accepted | One increment per accepted detector report; packets | Scalar count and count statistic |
| `positiveDetectionsReceivedAtTerminal` (Arctic) | Terminal, each unique positive detector report accepted | One increment per accepted positive report; detections | Scalar count and count statistic |

Terminal counts measure successfully delivered reports, after receiver PER and
the existing report path. A local positive decision can therefore exist even
when its report is not delivered.

The common `TargetObject` uses `simulations/common/ferry-route-one-week.bm` by
default. The route trace format is time and 3D position quadruples; route
geometry is read from the file rather than enforced in the shared noise code.
HarbourProtection uses its seven batteries, AntiSubmarine its seven mobile
nodes, and ArcticSurveillance its three fixed distance nodes without route
scaling. A zero decision at a distant Arctic node is valid.

The shared ferry emits four configured noise bands at 500 Hz, 3 kHz, 10 kHz,
and 25 kHz. Per-band powers in the root INI form a low-frequency-dominant
exploratory spectrum; they are not a measured vessel signature. This
channelized approximation lets the scalar radio model account for interference
on each modeled carrier without treating every band as equally strong. Ship
noise includes broadband and tonal components and changes with operating
conditions ([ITTC recommended procedure](https://www.ittc.info/media/11982/75-04-04-01.pdf),
[ship sound measurements](https://www.mdpi.com/2077-1312/10/3/328)).

The 30 s source update interval controls how often the moving source refreshes
its emitted power. It is a computation-oriented model setting, not a measured
ship timescale. The detector still samples once per second. A proposed 3%
delivery change is only a testing estimate for comparing paired runs; it is not
a model parameter, a guaranteed bound, or a validated vessel-impact criterion.
The estimates below are single-run observations and need repeated runs before
they can support a stable quantitative conclusion.

## Shared obstruction and route

All three scenario networks import `common.objects.TargetObject`. Its NED
default selects `common.mobility.ScheduledBonnMotionMobility`, so no scenario
names a HarbourProtection mobility class. The root `simulations/omnetpp.ini`
sets the weekly trace once; HarbourProtection overrides that trace only for its
30-day configuration. Both trace files live in `simulations/common/`.

The mobility module resolves the configured path against the active scenario
INI file before INET 4.6.0's `BonnMotionMobility` loads it. The noise source
reads the same time and 3D-position rows to schedule transmissions while the
mobility model interpolates the positions. Route coordinates, stops, and
direction changes come from the trace. Shared C++ checks the trace format,
finite values, increasing nonnegative times, and that at least one segment
moves; it does not encode harbour endpoints or a fixed route shape.
The mobility adapter follows INET 4.6.0's `BonnMotionMobility` initialization
contract ([version-matched source](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/single/BonnMotionMobility.cc),
accessed 2026-11-29).

## Configurations

| Scenario | Boat absent | Boat present | Receiver ramp example |
| --- | --- | --- | --- |
| HarbourProtection | `HarbourFerryOneWeekBoatAbsent` | `HarbourFerryOneWeekBoatPresent` | `HarbourBatteryPerRamp` |
| AntiSubmarine | `AntiSubmarineBoatAbsent` | `AntiSubmarineBoatPresent` | `AntiSubmarineReceiverPerRamp` |
| ArcticSurveillance | `ArcticSurveillanceBoatAbsent` | `ArcticSurveillanceBoatPresent` | `ArcticSurveillanceReceiverPerRamp` |

The paired configurations run for 7 days, use run 0, and inherit the shared
seed set 12345 and 12346. Each pair differs by `enableObstruction` only. The
receiver-ramp examples use a 10% to 80% linear ramp from 100 s to 500 s. A
receiver ramp is configured as a complete set of four values; when present it
overrides that receiver's shared PER, and when absent the shared PER applies.
ArcticSurveillance retains its existing n1 source-specific PER ramp separately;
the new receiver-ramp example sets that ramp to zero to isolate gateway PER.
No sweep is configured: each named scenario uses run 0 and its declared seed
set, with a 0 s warm-up and one 7-day replication. The shared INI declares two
RNGs; the propagation path-loss model uses RNG 1, while other default random
draws use RNG 0.

## Version-matched implementation references

Checked 2026-11-28 against the installed OMNeT++ 6.4.0 API documentation:

- [`cComponent::subscribe()` and `unsubscribe()`](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cComponent/), API reference, simulation-signal subscription section. Used by the shared detector to observe and release radio-medium arrivals.
- [`cIListener::receiveSignal()`](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cIListener/), API reference, callback overloads. Used to receive object-valued radio-medium signal events.
- [INI configuration sections](https://docs.omnetpp.org/6.4/userguide/ini-editor/), OMNeT++ 6.4 IDE User Guide, “Editing INI Files.” Used for named-config inheritance and paired scenario configurations.
- [Running the simulation](https://docs.omnetpp.org/6.4/tutorials/tictoc/part2/), OMNeT++ 6.4 tutorial, “Launching the simulation program” and “Running the simulation.” Used for the Qtenv command-line interface check.

The local build used OMNeT++ 6.4.0 and INET 4.6.0. Run commands and pending
validation details are recorded in the task handoff and `AIUSE.md`.
