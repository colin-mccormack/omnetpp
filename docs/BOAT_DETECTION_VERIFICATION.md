# Shared boat detection verification

## Environment and reproducibility

- OMNeT++ 6.4.0, build `260506-2cf25223fe`; INET 4.6.0.
- WSLg was active (`DISPLAY=:0`, `WAYLAND_DISPLAY=wayland-0`). The WSL distribution/version was not available to this process. No container was used.
- The shared INI declares RNG seeds 12345 and 12346, two RNGs, and maps path-loss fluctuation to RNG 1. Runs used run 0, 0 s warm-up, and the named 7-day configuration stop time.
- The paired configurations differ only by `enableObstruction`. Each pair uses the same scenario defaults and local ferry trace.
- Build: `opp_env run inet-4.6.0 -c "make -C src MODE=debug -j2"`.

## Full paired Cmdenv runs

Commands were run from the repository root. Result and log paths are under `/tmp` and were not added to the repository.

```sh
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c HarbourFerryOneWeekBoatAbsent -r 0 --cmdenv-express-mode=true --result-dir=/tmp/harbour-absent-week > /tmp/harbour-absent-week.log 2>&1'
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c HarbourFerryOneWeekBoatPresent -r 0 --cmdenv-express-mode=true --result-dir=/tmp/harbour-present-week > /tmp/harbour-present-week.log 2>&1'
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineBoatAbsent -r 0 --cmdenv-express-mode=true --result-dir=/tmp/antisub-absent-week > /tmp/antisub-absent-week.log 2>&1'
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineBoatPresent -r 0 --cmdenv-express-mode=true --result-dir=/tmp/antisub-present-week > /tmp/antisub-present-week.log 2>&1'
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f ArcticSurveillance/omnetpp.ini -c ArcticSurveillanceBoatAbsent -r 0 --cmdenv-express-mode=true --result-dir=/tmp/arctic-absent-week-final > /tmp/arctic-absent-week-final.log 2>&1'
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f ArcticSurveillance/omnetpp.ini -c ArcticSurveillanceBoatPresent -r 0 --cmdenv-express-mode=true --result-dir=/tmp/arctic-present-week-final > /tmp/arctic-present-week-final.log 2>&1'
```

Express mode changes Cmdenv progress output only. Model result recording stayed
enabled as declared by each scenario.

## Outcomes

The AntiSubmarine terminal-alert counts below were recorded before its status-
carried detector readings were introduced. They describe the earlier alert
packet path and are not verification results for the current AntiSubmarine
format; see the current smoke checks in `docs/ANTISUBMARINE_SCENARIO.md`.

| Scenario | Boat absent | Boat present | Terminal result |
| --- | --- | --- | --- |
| HarbourProtection | All seven batteries recorded 604,800 samples and zero positive detections. | All seven batteries recorded positive detections. | 691 positive `boatDetected=YES` rows in the terminal CSV; no positive rows in absent CSV. |
| AntiSubmarine | All seven mobile nodes recorded 604,800 samples and zero positive detections. | Mobiles n1, n2, n3, n4, and n6 recorded 1,155, 1,571, 1,698, 6, and 3,145 positive windows; n0 and n5 recorded zero. | 34,208 negative detector checks and no positive detector alerts in absent CSV; 97 positive `BoatDetected` rows in present CSV. |
| ArcticSurveillance | All three nodes recorded 604,800 samples and zero positives. | n0 recorded 2 positive windows; n1 and n2 recorded zero. | Absent: 9,965 detector reports and 0 positive detections at terminal. Present: 9,965 detector reports and 0 positive detections at terminal. The two local n0 positives did not coincide with a delivered positive 30-second report. |

Across the three scenarios, the absent runs show no local positives. The
HarbourProtection's present run meets the positive local and terminal-alert
checks. Arctic's more distant nodes remain valid zero-detection cases; the two
brief n0 decisions were not delivered as positive terminal reports.

## Receiver ramp checks

The three named ramp examples completed 600 s in Cmdenv with run 0. Startup
traces from the selected receivers report the expected values: 0.1 at 100 s,
0.45 at 300 s, and 0.8 at 500 s. The selected receivers were Harbour battery
index 4, AntiSubmarine mobile index 4, and ArcticSurveillance's acoustic
gateway. Other receivers have all four ramp parameters unset and use the
scenario shared PER (0.5, 0.3, and 0.3 respectively).

The Harbour ramp example also completed after using the existing one-week trace
and setting the medium's existing simultaneous-start policy to `ignore`; the
default shorter Harbour setup references a missing `ferry-route.bm` trace.

## Qtenv

WSLg display variables were present. The attempted launch was:

```sh
opp_env run inet-4.6.0 -c 'cd simulations && ../src/omnetpp_dbg -u Qtenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c HarbourFerryOneWeekBoatPresent -r 0 --sim-time-limit=600s --result-dir=/tmp/harbour-qtenv > /tmp/harbour-qtenv.log 2>&1'
```

Qtenv started and loaded its NED/image indexes without a reported startup
error. Interactive network setup, movement playback, and visual inspection
remain pending because this session has no GUI interaction or screenshot
capture control. The reproducible launch steps are in `docs/RUNNING.md`.

## Limitations

- Acoustic source level, transmit power, and threshold are explicitly
  unvalidated per-band proxies, not a measured ferry signature.
- Each paired profile uses one declared run number and the shared two-seed
  setup; this is verification of model behavior, not a statistical comparison.
- Detailed WSL distribution/version was unavailable. No claims are made about
  GUI appearance or movement animation beyond successful Qtenv startup.

## Shared ferry spectrum estimate

The shared source now emits separate bands at 500 Hz, 3 kHz, 10 kHz, and
25 kHz, with the center frequency, bandwidth, and power set once in
`simulations/omnetpp.ini`. The configured powers decrease with frequency
outside the existing 10 kHz band. This is a channelized exploratory profile,
not a measured ferry spectrum. Source power is refreshed at 30 s intervals;
the detector continues sampling at 1 s. The 3% delivery-change figure is a
testing estimate only. It is absent from source and configuration parameters
and is not a guaranteed bound or a validated acceptance threshold.

The current paired Cmdenv comparisons used run 0, shared seeds 12345 and
12346, and zero warm-up. HarbourProtection and AntiSubmarine were each limited
to one day to keep execution bounded; ArcticSurveillance ran the named full
week configurations. The comparisons use terminal-delivered report totals:

| Scenario and duration | Ferry absent | Ferry present | Observed change |
| --- | ---: | ---: | ---: |
| HarbourProtection, 1 day | 9,628 | 9,367 | 2.71% fewer |
| AntiSubmarine, 1 day | 8,599 | 8,438 | 1.87% fewer |
| ArcticSurveillance, 7 days | 9,401 | 9,305 | 1.02% fewer |

ArcticSurveillance's present run also recorded 261 PHY-error drops at the
acoustic gateway; its absent run recorded zero. Both runs recorded zero
positive detections at the terminal. In AntiSubmarine, the aggregate PHY-error
drop counts increased from 61,783 to 62,623 across mobile nodes and relay. The
HarbourProtection comparison is a one-day result, not a replacement for the
named seven-day experiment. One seed/run per pair cannot estimate variability,
and packet totals are not evidence of physical realism.

The one-day HarbourProtection commands were run from `simulations` with
`-f HarbourProtection/omnetpp.ini`, configurations
`HarbourFerryOneWeekBoatAbsent` and `HarbourFerryOneWeekBoatPresent`, run 0,
`--sim-time-limit=1d`, and output directories
`/tmp/ferry-spectrum-harbour-absent-day` and
`/tmp/ferry-spectrum-harbour-present-day`.
AntiSubmarine used the same flags with `-f AntiSubmarine/omnetpp.ini`,
configurations `AntiSubmarineBoatAbsent` and `AntiSubmarineBoatPresent`, and
output directories `/tmp/ferry-spectrum-antisub-absent-day` and
`/tmp/ferry-spectrum-antisub-present-day`. ArcticSurveillance used the full
week configurations with output directories
`/tmp/ferry-spectrum-arctic-absent-week-30s` and
`/tmp/ferry-spectrum-arctic-present-week-30s`. All runs used the debug
executable built with OMNeT++ 6.4.0 / INET 4.6.0. The raw results are local to
`/tmp` and are not retained in the repository.

These comparisons show a small but measurable effect in the tested runs. They
do not prove that the chosen source powers represent a real ship or that a 3%
change is reliably met across seeds, traffic loads, routes, or environmental
conditions. Qtenv movement inspection remains pending.
