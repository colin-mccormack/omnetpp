# Shared passive boat detection

## Model behavior

Each node uses the shared `PassiveAcousticDetector`. It evaluates one-second
windows and sends a detector report every 30 seconds. A window is positive when
packetless disturbance power is at least 10 nW and the signal is present for at
least 500 ms. Packet error rate affects report delivery, not the local
decision.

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
default. Each trace row supplies a time and 3D position. HarbourProtection
uses seven batteries, AntiSubmarine seven moving nodes, and ArcticSurveillance
three fixed-distance nodes. A zero reading at a distant Arctic node is a valid
outcome. AntiSubmarine's boat-present configuration overrides the default
trace with a copy whose depth is −50 m; its boat-absent configuration disables
the obstruction.

The shared source emits four configured bands at 500 Hz, 3 kHz, 10 kHz, and
25 kHz. Their powers are illustrative inputs, not a measured vessel signature;
the 10 kHz band has the highest configured power. The channelized source can
interfere with packet radios on overlapping bands. Real ship noise varies with
operating conditions ([ITTC recommended procedure](https://www.ittc.info/media/11982/75-04-04-01.pdf),
[ship sound measurements](https://www.mdpi.com/2077-1312/10/3/328)).

The source refreshes its emitted power every 30 seconds. This is a model
setting, not a measured ship timescale. Detectors continue sampling once per
second. One run per profile is not enough to estimate run-to-run variability.

## Shared obstruction and route

All three networks use `common.objects.TargetObject`, whose default mobility
type is `common.mobility.ScheduledBonnMotionMobility`. The root
`simulations/omnetpp.ini` selects the shared weekly route. HarbourProtection's
30-day configuration selects a monthly route; AntiSubmarine's boat-present
configuration selects its depth-adjusted route.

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

The boat-present/absent variants run for 7 days, use run 0, and inherit seeds
12345 and 12346. The Arctic and Harbour pairs differ only by
`enableObstruction`. AntiSubmarine's boat-present variant also selects its
scenario-specific depth-adjusted route. The receiver-ramp examples increase
PER linearly from 10% at 100 s to 80% at 500 s. A
receiver ramp is configured as a complete set of four values; when present it
overrides that receiver's shared PER, and when absent the shared PER applies.
ArcticSurveillance retains its n1-specific ramp in the baseline; its
receiver-ramp example disables that ramp to isolate gateway PER.
No parameter sweep or replication count is configured. The documented sample
uses run 0, a 0 s warm-up, and one 7-day run. The shared INI declares two RNGs;
path-loss variation uses RNG 1, and other default draws use RNG 0.

## Version-matched implementation references

Checked 2026-11-28 against the installed OMNeT++ 6.4.0 API documentation:

- [`cComponent::subscribe()` and `unsubscribe()`](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cComponent/), API reference, simulation-signal subscription section. The detector subscribes to radio-medium arrivals.
- [`cIListener::receiveSignal()`](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cIListener/), API reference, callback overloads. Used to receive object-valued radio-medium signal events.
- [INI configuration sections](https://docs.omnetpp.org/6.4/userguide/ini-editor/), OMNeT++ 6.4 IDE User Guide, “Editing INI Files.” Used for named-config inheritance and paired scenario configurations.
- [Running the simulation](https://docs.omnetpp.org/6.4/tutorials/tictoc/part2/), OMNeT++ 6.4 tutorial, “Launching the simulation program” and “Running the simulation.” Used for the Qtenv command-line interface check.

Use [Running the scenarios](RUNNING.md) for build and launch commands. The
current full-duration results are in
[Shared boat detection verification](BOAT_DETECTION_VERIFICATION.md);
`AIUSE.md` retains the dated change and run log.
