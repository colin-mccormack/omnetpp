# Acoustic Battery Network

## Two 31-day harbour scenarios (2026-11-04)

`simulations/HarbourProtection/omnetpp.ini` now has the shared `[General]` section
and two named configurations: `HarbourClear` and
`HarbourObstructionInterference`. Both run for 31 days, use the existing 30-day
battery lifetime, and configure 20 B status payloads every 1200 s. The alert
payload is modeled as 64 B plus the configured 1 B radio header. `HarbourClear`
places the obstruction at (100000 m, 100000 m); the interference scenario
places it at (6200 m, 0 m) and sets its noise transmission to 10 kHz center
frequency and 10 kHz bandwidth, matching the packet channel. These values are
exposed as `TargetObject` parameters so scenario configuration reaches the
nested noise transmitter. INET's shared
medium evaluates noise and signals at receivers within the modeled interference
range ([INET 4.6.0 Transmission Medium](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html),
accessed 2026-11-04). OMNeT++ named configurations inherit settings from
`[General]` ([OMNeT++ 6.4 INI User Guide](https://docs.omnetpp.org/6.4/userguide/ini-editor),
accessed 2026-11-04).

Alert generation remains tied to positive passive detections in the current
application; the 30 s sensor listening cadence does not guarantee an alert
packet every 30 s. The clear scenario's full 31-day run recorded zero alerts
because its obstruction is outside detection range. The requested periodic
alert workload therefore remains unresolved pending clarification; no
synthetic detection fields have been introduced.

The current acoustic baseline uses one shared INET scalar radio medium for continuous obstruction noise and battery-to-gateway packet transmissions. Battery and acoustic-enabled router endpoints use `ApskScalarRadio`; the obstruction has an INET `NoiseSource` registered with the same medium at 510 Hz center frequency and 980 Hz bandwidth. Packet radios use a 10 kHz carrier and 10 kHz bandwidth, so the source remains active in the medium but is outside the packet channel. Radio path loss uses the radio carrier; the 500 Hz `effectiveFrequency` remains for passive source-level estimates. Ethernet remains wired through r1-r2-r3 to `terminalHost`.

## Correlated transmission-loss variation

`AcousticPathLoss` retains its deterministic spherical-spreading plus Thorp-absorption loss and adds an optional zero-mean Gaussian fluctuation in dB. `AcousticBattery` configures a 3 dB stationary standard deviation and a 1 s exponential correlation time, using values supplied by the user as measured inputs; their measurement site, frequency band, and range applicability were not provided. The resulting linear power multiplier is log-normal. The passive sensor's static received-level calculation continues to use deterministic loss.

The time process is an Ornstein–Uhlenbeck (exponentially correlated Gaussian) process. For elapsed time `Δt`, it updates as `X(t+Δt) = exp(-Δt/τ) X(t) + σ sqrt(1-exp(-2Δt/τ)) Z`, where `Z` is a standard normal draw, `σ=3 dB`, and `τ=1 s`. Each unordered transmitter/receiver position pair and carrier frequency has an independent state; reverse-direction links at the same positions share that state. The first sample for each link is drawn from the stationary `Normal(0, σ²)` distribution. Repeated path-loss queries for that link at the same simulation time reuse the same sample. INET then combines the altered received power with configured background noise and interference for its existing SNIR/error model.

This is a correlated large-scale variability approximation. It does not simulate multipath, Doppler, frequency-selective fading, or acoustic waveforms. The inverse `computeRange()` remains the nominal deterministic inverse; the current INI disables radio range filtering, so it does not cull receptions based on that nominal range. Accurate deployment claims require validating the supplied `σ` and `τ` against measurements for the intended environment and frequency band.

Each battery has a local outbound queue and fixed 200 ms TDMA slot derived from its vector index (a through g). Status reports and positive-detection alerts share the queue. Every radio-delivered copy independently faces the explicit 0.5 receiver-side PER before next-hop filtering. The intended receiving battery or gateway makes its own decision on each hop; PHY reception errors caused by overlapping packet arrivals can add losses. This PER does not affect Ethernet.

For a battery-only receiver degradation, set `receiverPerStart`, `receiverPerEnd`, `receiverPerStartTime`, and `receiverPerEndTime` on one `*.battery[index]` in the INI file. The battery uses the configured shared PER before the start time, ramps linearly between the two times, and uses the end PER afterward. For example, `[Config HarbourBatteryPerRamp]` makes battery `e` (index 4) use PER 0.1 through 100 s, increase linearly to 0.8 at 500 s, then remain at 0.8. Gateways and other batteries retain the shared-medium PER. Both rates must be in [0,1], and times must satisfy `0s <= start < end`.

`AcousticNodeStatus` carries the battery ID and simulation send time in a modeled 20 B payload every 1200 s. Passive alerts are generated only after positive listening checks and share the same TDMA queue. Their fixed 38 B modeled payload stores battery ID and coordinates, alert and detection times, battery TTL, detection count, and received level in 0.1 dB units. It contains no obstruction range, position, or angle estimate. Adding the configured 1-byte radio header gives a 39 B frame, which occupies 62.4 ms at 5 kbps. Battery expiry stops status generation, detection alerts, and relay forwarding.

## Historical verification: active sonar prototype (superseded)

The superseded active-sonar prototype used an application-level point-target echo. It estimated range from round-trip time and added bearing error sampled uniformly from `-sonarBearingError` to `+sonarBearingError`. Its internal echo message carried measured range, bearing, and ping time to the battery application. Coordinates read from the configured obstruction module were simulation ground truth used only to synthesize those measurements. They were never included in echo messages or sent to the terminal. Each alert aggregated echoes since the prior alert into a count, mean measured range, mean ping time, and mean per-ping coordinate estimate derived from the battery's own location, measured range, and measured bearing. This fixed summary kept the modeled alert payload at 64 B regardless of the number of pings.

The initial obstruction is configured at `(6200 m, 0 m)`, the sonar range is each battery's 1 km `communicationRange`, sound speed is 1500 m/s, and bearing error is ±2 degrees. This is an application-level point-target model: it does not simulate reflected radio waveforms, object dimensions, material reflectivity, or target motion. INET carries the alert chunks through the existing acoustic and UDP paths; the custom sonar module supplies the missing reflection and sensor behavior. The target's coordinates are known only to the simulator's reflection model, the same way a test fixture supplies ground truth; battery reports contain sensor-derived estimates.

The obstruction uses INET 4.6.0's installed `misc/containership` icon. `canvasX` and `canvasY` only place the icon on the Qtenv canvas: `canvasX = originX + x × scale`, `canvasY = originY − y × scale`. The named origin and scale match the battery projection; y is subtracted because canvas pixels grow downward. Sonar and mobility still use physical x/y in metres. At the default `(6200 m, 0 m)` target, the display position is about `(1123, 600)` pixels. `AcousticSonarLocalization` places it within 1 km of batteries d, e, and f. `AcousticSonarAtRange`, `AcousticSonarInsideRange`, and `AcousticSonarOutsideRange` place the target respectively at, 1 m inside, and 1 m outside battery e's 1 km sonar limit. Reference: [OMNeT++ 6.4 Simulation Manual, Display Strings](https://docs.omnetpp.org/6.4/manual/#sec:graphics:display-strings), sections 8.4.7–8.4.8; INET 4.6.0 installed image `images/misc/containership.png` (checked 2026-10-07).

The historical terminal grouped active-sonar alert summaries by mean ping time within a configured 1 s `correlationWindow`, then combined per-battery coordinate estimates. That behavior and the evidence below describe the superseded active-sonar prototype, not the current passive listener.

Verified the sonar implementation on 2026-10-07 with OMNeT++ 6.4.0 / INET 4.6.0. `AcousticSonarLocalization`, run 0 / seed 12345 / 65 s, detected four echoes each at d/e/f. The sink emitted estimates `(6204.34 m, -1.94 m)` and `(6206.54 m, -0.78 m)`, both within 10 m of `(6200 m, 0 m)`. The exact-range and 1 m-inside scenarios each recorded four detections at battery e and zero at d/f; the 1 m-outside scenario recorded zero at e/d/f. The report-loss scenario still detected four locally at each in-range battery but had no sink estimate at packet error rate 1. The multi-node scenario detected four echoes each at d/e/f and emitted two estimates using two reports from two batteries; estimates were within 11 m of `(6500 m, -100 m)`. These runs verify detection bounds, repeated detections summarized in alerts, report loss, and multi-node estimate correlation. They do not verify an exact 1 s boundary case. Qtenv launched, loaded the network and image libraries, and showed no startup error; the icon's final rendered placement has not been visually inspected in a screenshot. Results were written under `/tmp/omnetpp-sonar-display` and `/tmp/omnetpp-AcousticSonar*-display`.

These historical active-sonar runs used run 0, seed 12345, 65 s, and Cmdenv. Their configurations and results are retained for provenance and do not verify the passive model.

Version-matched references accessed 2026-10-07: OMNeT++ 6.4 [`cSimpleModule::scheduleAt()` API](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cSimpleModule/) for scheduled echo-return and correlation events; INET 4.6.0 [Working with Packets](https://inet.omnetpp.org/docs/developers-guide/ch-packets.html) for typed `FieldsChunk` alert payloads.

## Current passive-acoustic model

The target starts one continuous 20–1000 Hz noise transmission at simulation time zero. The scalar radio medium's `NoiseSource` uses a 510 Hz center frequency and 980 Hz bandwidth; 500 Hz is the effective frequency used by the path-loss and sensor-level calculations. Battery sensors evaluate each completed one-second window at t=1, 31, 61 s, and so on. A positive check queues one alert immediately; no alert is generated for a negative check. The sensor reads the source and battery positions from INET `IMobility`, so the measurement uses the same configured 3D positions as the radio medium. The window represents a level measurement over the continuous source rather than simulated waveform samples or a hardware-calibrated hydrophone array. `ConstantSpeedPropagation` with a configured speed of 1500 m/s determines transmission arrival from distance; there is no additional random propagation delay.

For 3D distance `r = sqrt(dx² + dy² + dz²)` metres, modeled transmission loss is `10 k log10(max(r, 1)) + alpha(f) r/1000` dB, with `k=2` and Thorp absorption `alpha` evaluated at 0.5 kHz. Received level is target source level minus this loss. Detection requires both distance at or below the configurable sensing radius and received level at or above `max(110 dB, 90 dB ambient + 20 dB margin)`. A positive alert carries this received level; the model does not calculate or report an obstruction range, position, or angle estimate. The terminal records one received-level vector sample per unique alert and maintains the existing status, alert, and PHY-error packet counters.

Source coordinates are used only to determine 3D distance and synthesize received-level readings. Alerts retain the reporting battery's own x/y coordinates, but do not encode an estimate of the source's location or direction.

### 3D coordinates and Qtenv view

INET 4.6.0 `StationaryMobility` supplies `initialX`, `initialY`, and `initialZ`. The INI file configures the example sea surface at z=0 m, batteries and acoustic gateways at the seabed (z=−100 m), and the source at z=−5 m. These are illustrative coordinates, not site measurements. The radio medium uses these 3D mobility positions for acoustic radio propagation; the passive sensor reads the same mobility positions for its 3D distance.

Qtenv remains a top-down 2D view. Battery and gateway labels show their z coordinate. The coverage overlay shows the horizontal cross-section of each detection sphere at the source depth, centered at that battery's configured x/y position, and a 100 m by 20 m schematic outline marks the ship footprint; its 10 m draft is stated in the ship label. The visualizer draws after INET's final initialization stage so it reads the batteries' configured mobility positions instead of their default pre-initialization coordinates. This uses OMNeT++ 6.4's [multi-stage initialization](https://docs.omnetpp.org/6.4/manual/index#sec:sim-lib:initialization) and the [INET 4.6 initialization-stage definitions](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/common/InitStages.h). The dimensions are visual aids only and do not change propagation or detection. This display is not a 3D scene and does not model surface/seabed boundaries or obstruction shadowing.

`AcousticPassiveVerticalInsideRadius` and `AcousticPassiveVerticalOutsideRadius` place a battery directly below the source with 95 m vertical separation and configure radii of 96 m and 94 m, respectively. They check that vertical distance alone affects the 3D range decision. `AcousticPassiveOutsideRadius` also inherits the example source/battery depths, so its separation includes both horizontal and vertical components.

The level-to-power conversion uses seawater density 1025 kg/m³, sound speed 1500 m/s, and a normalized 1 m² receiver aperture. The default 183 dB re 1 μPa target level corresponds to about 1.2977 W in this radio-power representation. The shared scalar background-noise power is -61.87 dBm. Current packet radios use a 10 kHz carrier and bandwidth, 5 mW transmit power, -57.87 dBm sensitivity and energy-detection thresholds, and a 4 dB SNIR threshold. These conversions and source levels are simulation assumptions, not validated equipment characteristics. The 5 kbps bitrate and 200 ms TDMA slots are abstract settings, not evidence of a modem operating in this acoustic band.

`AcousticPassiveOverlap` puts battery a at `(0 m, 500 m)`, battery b at `(0 m, 1000 m)`, and the stationary source at `(0 m, 750 m)`. Both batteries have a 250 m horizontal offset and 95 m vertical separation, so each should detect every positive listening check. `AcousticPassiveOutsideRadius` gives battery a a 1001 m horizontal offset plus 95 m vertical separation (about 1005.5 m slant range). `AcousticPassiveBelowThreshold` lowers source level to the 90 dB ambient level. `AcousticPassivePacketDelivery` retains the explicit 0.5 PER on each acoustic reception hop.

### Historical passive-model verification before alert simplification, 2026-10-13

Build used OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. The debug build completed after regenerating the ignored `src/Makefile` with `opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg` and running `opp_env run inet-4.6.0 -c 'make -C src MODE=debug -j2'`.

All Cmdenv runs used run 0, seed 12345 (`seed-0-mt = 12345`), warm-up 0 s, and the scenario stop time. `AcousticPassiveOverlap` ran to 65 s and recorded three completed windows and three detections at both battery a and b. Repeating run 0 with the same seed produced the same counters and event count (1086) for the earlier alert format. `AcousticPassiveOutsideRadius` ran to 35 s and recorded two windows but zero detections at every battery, including battery a at 1001 m. `AcousticPassiveBelowThreshold` ran to 35 s and recorded two windows but zero detections at every battery. After changing alert distances to integer metres, the project rebuilt and `AcousticPassiveOverlap` again recorded three checks, detections, and generated alerts at both a and b (event #1112). `AcousticPassivePacketDelivery` with the metre-based 56 B alert payload ran to 120 s at explicit PER 0.5: batteries d, e, and f each recorded four detections and generated four alerts; the r3 gateway recorded three receiver-PER drops, accepted seven alerts and two statuses, and forwarded those nine packets to the terminal. The application payload delivered was 432 B (`7 × 56 B + 2 × 20 B`). Alerts remain subject to independent per-hop PER and additional radio/SNIR loss, so delivery counts are run-specific and do not estimate total loss probability.

Qtenv launched under the available WSLg environment and loaded the model and image libraries. The process was stopped after 20 s; the network canvas and coverage circles could not be visually inspected through this session, so visual confirmation remains pending. Logs and raw `.sca`/`.vec` results for these checks were retained under `/tmp/omnetpp-passive-*` during validation.

Version-matched sources checked 2026-10-13: [INET 4.6.0 Transmission Medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html), sections “RadioMedium,” “Path Loss Models,” and “Background Noise Models”; [INET 4.6.0 `ScalarRadioMedium.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/medium/ScalarRadioMedium.ned), [`ApskScalarRadio.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/apsk/packetlevel/ApskScalarRadio.ned), [`NoiseSource.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/noise/NoiseSource.ned), [`NoiseTransmitter.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/noise/NoiseTransmitter.ned), and [`IPathLoss.h`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/contract/packetlevel/IPathLoss.h); [OMNeT++ 6.4 Canvas API](https://docs.omnetpp.org/6.4/api/group__Canvas.html) for `cOvalFigure`/`cCanvas` coverage rendering.

The recorded metrics include per-battery total and per-type generation/forwarding counts, locally queued and transmitted counts, receiver-PER-dropped-copy and ignored-copy counts, and expiry events; gateways record total and per-type accepted/UDP-forwarded counts as well as receiver-PER drops and ignored copies; the terminal records total and per-type UDP receipts.

Sources: OMNeT++ 6.4.0 and INET 4.6.0 installed sources; [OMNeT++ documentation](https://omnetpp.org/documentation/) and the installed OMNeT++ 6.4 Simulation Manual (NED conditional/loop connections and display-string vector arrangement), accessed 2026-09-22.

### 3D mobility verification, 2026-10-14

Build and construction used OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. The ignored source Makefile was regenerated with `opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg`, then all debug sources were rebuilt with `make -C src MODE=debug -B -j2`. The tracked `src/omnetpp_dbg` executable was restored to its pre-build contents.

Cmdenv checks used run 0, seed 12345, warm-up 0 s, and the configuration stop time. The 35 s `AcousticPassiveVerticalInsideRadius` run recorded two listening checks and two detections at battery a with 95 m vertical separation and a 96 m radius. `AcousticPassiveVerticalOutsideRadius` recorded two checks and zero detections with the same separation and a 94 m radius. The 65 s `AcousticPassiveOverlap` run recorded three detections at both a and b. Raw `.sca` and `.vec` files are under `/tmp/omnetpp-3d-vertical-inside`, `/tmp/omnetpp-3d-vertical-outside`, and `/tmp/omnetpp-3d-overlap`.

Qtenv launched the `AcousticBattery` configuration and loaded the network and image libraries; it was stopped after 20 s. Its canvas and range overlay were not visually inspected, so the visual check remains pending. The launch log is `/tmp/omnetpp-3d-qtenv.log`.

Build and run commands used the `opp_env run inet-4.6.0` environment:

```sh
opp_env run inet-4.6.0 -c 'cd src && opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg'
opp_env run inet-4.6.0 -c 'make -C src MODE=debug -B -j2'
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c AcousticPassiveVerticalInsideRadius -r 0 --result-dir=/tmp/omnetpp-3d-vertical-inside'
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c AcousticPassiveVerticalOutsideRadius -r 0 --result-dir=/tmp/omnetpp-3d-vertical-outside'
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c AcousticPassiveOverlap -r 0 --result-dir=/tmp/omnetpp-3d-overlap'
opp_env run inet-4.6.0 -c 'cd simulations && timeout 20s ../out/clang-debug/src/omnetpp_dbg -u Qtenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c AcousticBattery -r 0 --result-dir=/tmp/omnetpp-3d-qtenv'
```

Version-matched references checked 2026-10-14: [INET 4.6.0 Node Mobility guide](https://inet.omnetpp.org/docs/users-guide/ch-mobility.html), “StationaryMobility”; [`IMobility.h` in INET 4.6.0](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/contract/IMobility.h), `getCurrentPosition()` and its 3D coordinate contract; [`Coord.h` in INET 4.6.0](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/common/geometry/common/Coord.h), `distance()`; and [OMNeT++ 6.4 Canvas API](https://docs.omnetpp.org/6.4/api/group__Canvas.html) for the 2D coverage and ship-outline figures.

### Elevation bearing and z estimate verification, 2026-10-14

Added independent uniform ±2 degree noise to elevation bearing, matching the configured horizontal-bearing error. Each alert now carries a signed elevation angle in centidegrees and estimated source z in metres. Its modeled payload is 62 B and the configured 1 B radio header makes a 63 B frame, taking 100.8 ms at 5 kbps. Terminal event estimates detection-count-weighted x/y/z positions and a 3D RMS spread.

The project rebuilt successfully with OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. Run 0 / seed 12345: `AcousticPassiveVerticalInsideRadius` recorded two detections at battery a; `AcousticPassiveVerticalOutsideRadius` recorded zero; and `AcousticPassiveOverlap` recorded three at batteries a and b. The overlap run delivered four alert packets to the terminal, but its estimate and report-angle vectors contained no samples, so terminal estimate output is not yet verified. A verbose Cmdenv trace also stopped at the existing noise-source scheduling event with a simtime range error; the standard express-mode runs above completed. Qtenv was not exercised for this data-field change. Build/run outputs were placed under `/tmp/omnetpp-elevation-*`.

## Static routes and Qtenv status

The explicit routeMap in omnetpp.ini is the routing policy. It is intentionally
not optimized or recalculated by the model: each battery reads only its own
configured next hop. Update that one configuration value when the intended
closest route changes.

Battery `x`, `y`, and `z` values in `omnetpp.ini` are passed to INET
`StationaryMobility` as the physical position. To move a battery, edit its three
coordinates, for example `*.battery[2].x = 3200m`,
`*.battery[2].y = -500m`, and `*.battery[2].z = -100m`. Gateway
`acousticX`, `acousticY`, and `acousticZ` use the same rule. The model projects
x/y onto the 2200 by 1400 Qtenv canvas for display; this does not change the
physical mobility position.

Battery and router mobility do not rewrite their projected display positions.
Their INET mobility coordinates are the physical positions used by the radio
medium, while the x/y projection places the acoustic nodes in the blue canvas
and keeps the router icons aligned with the backbone row at Qtenv y=600.

Battery IDs in `routeMap` are derived from the battery vector index:

| Battery configuration | Route-map ID |
| --- | --- |
| `battery[0]` | `a` |
| `battery[1]` | `b` |
| `battery[2]` | `c` |
| `battery[3]` | `d` |
| `battery[4]` | `e` |
| `battery[5]` | `f` |
| `battery[6]` | `g` |

The shared display-label helper in `src/common/format/NodeLabels.h` maps
AntiSubmarine mobile IDs `n0`–`n6` to the same `a`–`g` labels already used by
these HarbourProtection batteries. It changes displayed IDs and indexed node
paths only; payload bytes and model identities remain unchanged. Harbour
gateways retain their `r1`–`r3` names, and the terminal retains `terminalHost`.

The Qtenv display refreshes labels without changing model state. Batteries show
their ID, alive/expired state, next hop, local queue depth, transmission
counts, and z coordinate. Gateways show accepted, UDP-forwarded, ignored copies,
and z coordinate. The coverage visualizer draws the horizontal cross-section
of the configured sensing sphere at the source depth; the received-level
threshold may further reduce actual detections. Animated acoustic frames are
named Status or Alert source#sequence: sender->nextHop.

Historical unit-disk baseline verification completed on 2026-09-23 with OMNeT++ 6.4.0 and INET 4.6.0:

- Build: `opp_env run inet-4.6.0 -c 'cd /home/opp_env/default_workspace/workspace/omnetpp && make MODE=debug -j2'`.
- Smoke run: from `simulations`, execute
  `../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c AcousticBatterySmoke`
  inside the INET 4.6.0 `opp_env` environment. Run 0, seed `12345`, reached
  120 s with zero PER drops, gateway receipts of 12/12/18 for r1/r2/r3, and
  42 terminal UDP receipts. Battery a forwarded six reports from b in its own TDMA slots.

The historical unit-disk Qtenv rendering was not exercised. Current scalar-radio
Qtenv startup was checked in the passive-model verification above; rendered
coverage circles and labels still need visual inspection.

Sources: installed OMNeT++ 6.4.0 `cSimpleModule::refreshDisplay()` API and
display-string API; installed INET 4.6.0 `GenericRadio.cc`,
`GenericTransmitter.ned`, and `UnitDiskRadioMedium.ned`; [OMNeT++ 6.4
documentation](https://docs.omnetpp.org/6.4/), accessed 2026-09-23; [INET 4.6
transmission-medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html),
accessed 2026-09-23.


## Historical verification: shared receiver-side PER (unit-disk prototype)

The acoustic loss setting is `radioMedium.packetErrorRate`. Battery and gateway
applications read this one medium parameter at initialization and apply an
independent decision to every radio-delivered copy before checking its target.
Receiver PER drops have their own `framesReceiverPerDropped` statistic; a
successful but non-target copy remains counted as ignored. Ethernet forwarding
is outside this explicit PER model.

Verified 2026-09-30 with OMNeT++ 6.4.0 and INET 4.6.0, seed `12345`, run 0,
`AcousticBatterySmoke` (120 s):

- Build: generated the ignored debug Makefile with
  `opp_env run inet-4.6.0 -c 'cd src && opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg'`,
  then ran `opp_env run inet-4.6.0 -c 'make MODE=debug -j2'`.
- PER `0`: gateways r1/r2/r3 accepted and forwarded 12/12/18 frames; the
  terminal received 42 UDP packets. Receiver-PER drops were zero.
- PER `1`: gateways recorded 12/12/18 receiver-side drops and accepted zero;
  the terminal received zero packets. In-range copies at battery receivers
  were also counted as PER drops before target filtering.
- PER `0.5`: gateways accepted/forwarded 9/7/10 frames and recorded 5/5/8
  receiver-side drops; the terminal received 26 packets. Battery `a` forwarded
  five relayed frames and recorded one receiver-side drop, showing separate
  decisions at the relay and gateway.
- Invalid PER `1.01` failed during initialization with the expected
  `[0, 1]` validation error.
- Result files are archived under
  `simulations/Results/HarbourProtection/Archive/LegacyChecks/Per0Final`,
  `Per1Final`, and `PerHalfFinal`.
  Qtenv was not exercised; GUI inspection remains pending.

API provenance for the shared medium lookup: OMNeT++ 6.4.0
`cComponent::findModuleByPath()` and `cComponent::hasPar()`; official API
reference: https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cComponent/,
accessed 2026-09-30. The relative `^.^.radioMedium` path resolves from both
battery and gateway applications in the verified network.


## Historical verification: typed status and active-sonar alert packets

The message compiler generates `AcousticNodeStatus` and `AcousticNodeAlert` as INET `FieldsChunk` classes. Status chunks have a modeled length of 20 B; alerts have a fixed modeled length of 64 B, including the sonar summary. Both retain their typed fields through the acoustic frame and UDP payload. Battery IDs use the existing `a`–`g` route-map IDs; alert coordinates use the battery's configured physical `x`/`y`; alert lifetime is `max(0, batteryLifetime - simTime())` in seconds. `AcousticTerminalSink` subclasses INET's `UdpSink`, checks the received chunk type, and records separate terminal counters.

The terminal also writes accepted payloads to `${resultdir}/terminal-messages.csv` and emits a `TERMINAL_MESSAGE` log line. `payload_content` contains the decoded fields, and `payload_hex` is the complete fixed-size byte representation. Status bytes are ASCII node ID, signed 64-bit `sentAt` nanoseconds, then zero padding to 20 B. Alert bytes are ASCII node ID, signed 64-bit `sentAtMs`, signed 32-bit `xMeters`, `yMeters`, `batteryTtlSec`, and `detectionCount`, signed 64-bit `meanDetectionTimeMs`, signed 32-bit `receivedLevelDeciDb`, then zero padding to 64 B; integers are big-endian. Cmdenv is configured to show INFO-level packet records. This byte representation is generated from the typed fields at the terminal because the custom `FieldsChunk` classes do not have INET byte serializers registered.

The terminal log also includes `hop_history`, a semicolon-separated path of `node|received_time_s|sent_time_s` records. Battery send times are the actual TDMA transmissions; router times mark packet acceptance and handoff in the IPv4 path. This diagnostic metadata does not change the configured 20 B status or 64 B alert chunk lengths or the logged payload bytes. The shared formatter and IPv4 hook live in `src/common/packets/AcousticHopHistory.*` and `src/common/nodes/PacketHopHistoryHook.*`; AntiSubmarine uses the same code for its 60 B/180 B status reports and relay-to-terminal path.

### Hop-history verification (2026-11-17)

The per-hop history is stored on the typed status/alert chunk and updated at acoustic transmission/receipt and IPv4 pre-routing/post-routing hooks. The fields are diagnostic metadata; the custom terminal byte encoder continues to emit the original fixed-size status and alert formats.

- Environment: OMNeT++ 6.4.0, INET 4.6.0, Cmdenv; `HarbourClear`, run 0, seed-0 `12345`, seed-1 `12346`, 660 s stop time.
- Build: generated the INET-aware ignored Makefile with `opp_makemake -f --deep -KINET_4_6_0_PROJ=../../inet-4.6.0 -DINET_IMPORT -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg`, then built with `make -C src MODE=debug -j2`.
- Run: `opp_env run inet-4.6.0 -c 'cd simulations && /tmp/omnetpp-hop-history-candidate -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarbourProtection/omnetpp.ini -c HarbourClear -r 0 --result-dir=/tmp/harbour-hop-history-final'`.
- Result: all 65 terminal CSV rows had complete, monotonic hop records (3 status, 62 alert; 37 paths had more than two nodes). Source battery send times included TDMA queue delay. Status/alert payload lengths remained 20 B/64 B and matched their 40/128 hex-character payload representations. Qtenv was not exercised.
- References accessed 2026-11-17: [INET 4.6.0 Developer’s Guide, “Working with Packets”](https://inet.omnetpp.org/docs/developers-guide/ch-packets.html) describes packet chunks and encapsulation; [INET 4.6.0 User’s Guide, “The IPv4 Protocol Family”](https://inet.omnetpp.org/docs/users-guide/ch-ipv4.html) describes router forwarding. The hook signatures were checked against installed INET 4.6.0 `src/inet/networklayer/contract/INetfilter.h` (`datagramPreRoutingHook` and `datagramPostRoutingHook`).

Verified 2026-09-30 with OMNeT++ 6.4.0 and INET 4.6.0, run 0, seed `12345`:

- Build: `opp_env run inet-4.6.0 -c 'cd /home/opp_env/default_workspace/workspace/omnetpp && make -C src MODE=debug -j2'` succeeded after generating the ignored Makefile with `opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg` from `src`.
- `AcousticPacketTypes` ran in Cmdenv to 1201 s with `radioMedium.packetErrorRate = 0`. Every battery generated 2 statuses and 41 alerts. Gateways accepted status/alert counts of 3/80 at r1, 4/80 at r2, and 6/85 at r3. The terminal received 13 statuses and 245 alerts (258 packets total); its recorded payload total was 15,940 B, equal to `13 × 20 B + 245 × 64 B`. The explicit application-side receiver PER-drop count was zero. INET radio reception also recorded erroneous receptions with PER zero, so terminal receipts are below generation; the scenario verifies type preservation and counters, not lossless delivery.
- `AcousticPacketExpiry` ran to 65 s with each battery lifetime set to 60 s. Every battery recorded one expiry, one generated status, and two generated alerts; no stream generated packets after expiry.
- Qtenv loaded the NED model and images under the available display session. The launch was stopped after 15 s because the interactive window cannot be inspected through this environment; visual inspection of packet animation and labels remains pending.
- Historical result files for these checks were not present in the workspace
  during result consolidation; their former `simulations/HarbourProtection/results/`
  paths no longer exist.

The implementation uses the installed INET 4.6.0 packet chunk and `UdpSink::processPacket()` APIs. Version references: [INET 4.6.0 Working with Packets](https://inet.omnetpp.org/docs/developers-guide/ch-packets.html), accessed 2026-09-30; [OMNeT++ 6.4 API reference](https://docs.omnetpp.org/6.4/api/), accessed 2026-09-30. The message compiler generated the typed chunks successfully with the installed OMNeT++ 6.4.0 toolchain.


## Acoustic propagation

INET 4.6.0 `ConstantSpeedPropagation` models arrival from distance and the configured 1500 m/s propagation speed. The obstruction remains a continuous `NoiseSource` in the shared radio medium. Passive alert detections continue to use the configured source level and the analytical Thorp/spreading loss calculation described above; removing the randomized delay does not change that received-level calculation.

The modeled alert payload is 38 B plus a 1 B radio header. Its airtime at the configured 5 kbps is 62.4 ms. Actual packet receipt remains subject to the configured receiver-side packet error rate and PHY reception errors.

Version-matched references, accessed 2026-10-18: [INET 4.6.0 Transmission Medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html), sections “RadioMedium” and “Path Loss Models”; INET 4.6.0 [`ConstantSpeedPropagation.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/propagation/ConstantSpeedPropagation.cc).

### Alert simplification and deterministic propagation verification, 2026-10-18

Build used OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. The ignored Makefile was regenerated from `src` with `opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg`. The alert `.msg` header was regenerated with `opp_msgtool cpp -I../../inet-4.6.0/src common/packets/AcousticNodeAlert.msg`, then `make -C src MODE=debug -j1` succeeded. A parallel build had exposed concurrent generation of the same message header through two relative paths; serial generation/build completed successfully.

Cmdenv run 0, seed 12345, warm-up 0 s: `AcousticPassiveOverlap` completed at 65 s after 837 events. Batteries a and b each recorded three listening checks, detections, and generated alerts. The terminal received two alerts and four statuses with zero PHY-error drops, recorded two received-level samples at 134.4 dB, and counted 156 B of application payload (`2 × 38 B + 4 × 20 B`). `AcousticBattery` completed at 120 s after 1271 events. Batteries d, e, and f each recorded four detections and generated four alerts. The terminal received six alerts and four statuses with zero PHY-error drops, recorded six received-level samples, and counted 308 B (`6 × 38 B + 4 × 20 B`). Results are under `/tmp/omnetpp-alert-simplification-overlap2` and `/tmp/omnetpp-alert-simplification-battery2`.

Static checks confirmed that the configured obstruction still has `sleepInterval = 0s` and a 31-day noise transmission, propagation is `ConstantSpeedPropagation` at 1500 m/s, and the runtime source/configuration no longer references the removed delay module or estimate fields. Qtenv was not exercised because this change did not alter the visual topology or GUI behavior. The runs verify construction, continued periodic listening/detection, packet delivery, reduced payload length, and received-level recording; they do not validate the analytical channel against measured underwater data.

## Rejecting PHY-corrupted reports

Battery relays and acoustic gateways now drop INET packets for which
`Packet::hasBitError()` is true before applying the separate configured
receiver-side packet error probability or routing the frame. The terminal
similarly rejects an error-marked UDP packet before decoding a status or alert.
The `framesPhyErrorDropped` and `packetsPhyErrorDropped` count statistics
separate these corruption drops from `framesReceiverPerDropped`, which is the
independent application-side random loss model.

Verified 2026-10-14 with OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET
4.6.0. The debug build succeeded. `AcousticBattery`, run 0 / seed `12345`,
completed at 120 s. With the existing obstruction noise retained at 1.2977 W,
the run recorded PHY-error drops at the three acoustic gateways (2 at r1, 2 at
r2, 11 at r3) and no accepted status or alert packets at any gateway. Thus the
new counters prevent corrupted traffic from appearing as valid route delivery;
this configuration still does not deliver intact packets to the gateways.
Qtenv was not exercised. Result files are under
`/tmp/omnetpp-route-errors-fixed`.

API checked against the installed INET 4.6.0 source:
[`Packet::hasBitError()`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/common/packet/Packet.h)
and [`UdpSink::processPacket()`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/applications/udpapp/UdpSink.cc),
accessed 2026-10-14.


## Acoustic packet link tuned around the obstruction noise band

The packet radios use a 10 kHz carrier and 10 kHz bandwidth, while the
obstruction's existing 510 Hz / 980 Hz noise transmission remains active in
the shared medium. The bands do not overlap, so the obstruction is still
modeled as a noise source but does not corrupt these packet transmissions.
Radio path loss now uses the carrier frequency passed by INET; the configured
500 Hz value remains the passive sensor's frequency for its source-level and
range estimates. The INET scalar background-noise bandwidth matches the radio
bandwidth; its configured power remains unchanged.

At 10 kHz, the current spreading-plus-Thorp model gives approximately 61.19 dB
loss at 1 km. With 5 mW transmit power, the estimated received power is
-54.20 dBm, about 3.67 dB above the configured -57.87 dBm sensitivity and
energy-detection levels. Against the unchanged -61.87 dBm background-noise
power, estimated SNIR is 7.67 dB, about 3.67 dB above the 4 dB SNIR threshold.
These are radio-equivalent model values, not measured acoustic modem
specifications.

After changing the TDMA slot spacing to 200 ms, verified `AcousticBattery`
with OMNeT++ 6.4.0 / INET 4.6.0, run 0, seed `12345`, 120 s. With configured
receiver-side random PER 0.5, the terminal received five status packets and
four alerts. With PER overridden to zero as a route diagnostic, the terminal
received all seven status packets and all twelve alerts generated by batteries
d, e, and f. The r3 gateway accepted all three status packets and twelve
alerts; it recorded zero PHY-error drops. Thus the longer slot spacing
resolved alert-arrival overlap in this deterministic run. The normal 0.5 PER
still drops receiver copies as configured. Qtenv inspection remains pending.
Results are under `/tmp/omnetpp-route-200ms-default` and
`/tmp/omnetpp-route-200ms-no-per`.

Version-matched source checked 2026-10-14: INET 4.6.0
[`ApskErrorModel.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/apsk/packetlevel/errormodel/ApskErrorModel.cc),
[`BpskModulation.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/modulation/BpskModulation.cc),
and [`IsotropicScalarBackgroundNoise.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/backgroundnoise/IsotropicScalarBackgroundNoise.cc).

## Correlated path-loss fluctuation implementation, 2026-11-01

`AcousticPathLoss` now adds a user-configured, zero-mean, exponentially correlated Gaussian loss term to the deterministic Thorp/spreading loss at packet reception. The `AcousticBattery` baseline uses the user-supplied `3 dB` stationary standard deviation and `1 s` correlation time. Each unordered endpoint-position pair and carrier frequency owns a stationary Ornstein–Uhlenbeck process; the same-time query reuses its value. Since the measurement environment and frequency/range applicability were not provided, these settings are configured inputs, not independently validated channel statistics. The passive sensor's received-level calculation and deterministic range inverse are unchanged. `rangeFilter` remains disabled, so the nominal inverse range does not filter receptions.

Validation used OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. The debug build completed with `opp_env run inet-4.6.0 -c "make -C src MODE=debug -j2"`. RNG 0 remains explicitly seeded 12345 for existing random packet loss; RNG 1 is explicitly seeded 12346 for path loss, and `radioMedium.pathLoss.rng-0=1` maps its local stream to that dedicated global stream. Cmdenv `AcousticBattery`, run 0 / those seeds / 120 s completed at event 1272 and recorded nine terminal alerts and four statuses. A repeated run with the same seeds matched event count and counters. With `fluctuationStdDev=0dB`, the same 120 s scenario completed at event 1271 and recorded six alerts and four statuses; this single-run difference demonstrates changed outcomes for this seed, not a statistically validated performance effect. A 1 s zero-standard-deviation run also constructed and completed; a run with `fluctuationCorrelationTime=0s` failed during initialization with the expected parameter-validation error. The normal run initially exposed unset required APSK transmitter parameters on the receive-only routers after their config cleanup; the INI now supplies the same bitrate, header length, preamble duration, and modulation as the battery radios so the receive-only radio modules construct. Qtenv was not exercised. Final RNG-isolated result files are under `/tmp/omnetpp-acoustic-fluctuation-final`, `/tmp/omnetpp-acoustic-fluctuation-final-repeat`, and `/tmp/omnetpp-acoustic-fluctuation-final-zero`; initial-stream-isolation checks are retained separately under `/tmp/omnetpp-acoustic-fluctuation-check` and `/tmp/omnetpp-acoustic-fluctuation-repeat`.

Version-matched sources accessed 2026-11-01: OMNeT++ 6.4 [`cComponent::normal()` API](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cComponent/) and [Simulation Manual §7.3, RNG mapping and independent streams](https://docs.omnetpp.org/6.4/manual/index#sec:sim-lib:random-numbers); INET 4.6.0 [`IPathLoss.h`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/contract/packetlevel/IPathLoss.h) for the transmission/arrival path-loss interface, and [`ScalarMediumAnalogModel.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/analogmodel/scalar/ScalarMediumAnalogModel.cc) for its per-reception use; Stojanovic et al., [Statistical Modeling of Large-Scale Signal Path Loss in Underwater Acoustic Networks](https://pmc.ncbi.nlm.nih.gov/articles/PMC3649363/) for statistical transmission-loss variability in underwater networks.

## Coverage overlay initialization fix, 2026-10-14

The coverage module previously read battery mobility positions during its own one-stage initialization. Since the network compound module initializes before its child modules, the mobility modules could still report default coordinates, stacking otherwise distinct rings. The visualizer now uses INET multi-stage initialization and draws at `INITSTAGE_LAST`, after stationary mobility positions are set and before Qtenv opens. It still draws one top-down circle per battery using the 3D detection sphere's horizontal cross-section at source depth.

Rebuilt successfully with OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. `AcousticBattery`, run 0 / seed 12345, completed in Cmdenv with a 1 s stop time. Qtenv launched `AcousticBattery` and created output files under `/tmp/omnetpp-coverage-qtenv`; the canvas itself was not captured for visual inspection, so visible ring placement remains pending. `git diff --check` passed. Initialization behavior is based on the OMNeT++ 6.4 [multi-stage initialization manual](https://docs.omnetpp.org/6.4/manual/index#sec:sim-lib:initialization) and INET 4.6.0 [`InitStages.h`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/common/InitStages.h), checked 2026-10-14.

## Projected isometric Qtenv scene, 2026-11-03

INET 4.6.0's `SceneCanvasVisualizer.viewAngle` supplies the isometric transform. `simulations/HarbourProtection/omnetpp.ini` sets `viewAngle = "isometric"`, plus a view scale and translation; `HarbourProtectionNetwork` includes the scene visualizer only when acoustic visualization is enabled. The custom `AcousticCoverageVisualizer` uses INET's `CanvasProjection` for the module icons, seabed grid, depth-projected detection slices, and illustrative ship footprint. The network background and seabed plane use the same opaque deep-sea blue (`#145d77`), so there is no light outer field or contrasting seabed rectangle. The projection affects presentation only; physical mobility and acoustic coordinates remain unchanged. This is a fixed 2D projection, not a rotatable 3D scene. The current nodes use stationary mobility, and the custom scene is drawn at `INITSTAGE_LAST`.

Version-matched sources accessed 2026-11-03: INET 4.6.0 [isometric environment showcase](https://inet.omnetpp.org/docs/showcases/visualizer/osg/environment/doc/index.html), [`SceneCanvasVisualizer.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/visualizer/canvas/scene/SceneCanvasVisualizer.ned), and [OMNeT++ 6.4 Canvas API](https://docs.omnetpp.org/6.4/api/group__Canvas.html). Build succeeded with OMNeT++ 6.4.0 / INET 4.6.0. `AcousticBattery`, run 0 / seed 12345, initialized and reached the 1 s stop time in Cmdenv. Qtenv loaded the project and INET images during the timed startup check; human inspection of the rendered canvas remains pending.

## Scheduled ferry crossings

`HarbourScheduledFerry` selects a small path-resolving subclass of INET's
`BonnMotionMobility` for the existing `obstruction` object. Set its
`mobility.traceFile` to a one-line BonnMotion
trace containing one line of whitespace-separated `time x y z` quadruples in
metres and seconds (`nodeId=0`, `is3D=true`). Each movement segment must cross between `(0, 0, -5) m` and
`(6500, 0, -5) m`; segment directions must alternate. Repeated endpoint
coordinates encode waiting time. Segment timestamps define the transit speed
and pass times, so no schedule is embedded in C++.

The scheduled noise source reads the same trace. It starts one noise
transmission for each moving segment and gives INET the segment's start and end
positions, leaving the source silent during endpoint waits. Static target
configurations keep the original continuous noise behavior. Passive alerts
remain generated by each battery's existing periodic listening checks, so
alert times are quantized by the configured listening interval.

Battery and gateway receiver apps emit `interferenceDetected` when a frame
arrives marked with a PHY bit error. This is a node-side count and has the same
trigger as the existing `framesPhyErrorDropped` counter; it is an explicit
interference indicator, not proof that the ferry caused each error. The
existing minimum-SNIR vector and PHY-error count remain available for analysis.
`HarbourScheduledFerryQuiet` uses the same route and timing with the ferry
source power set to `0 W`, so it is a quiet comparison without changing the
radio frequency band.

### Run the short demonstration

Select `HarbourFerry90MinuteDemo` in the IDE's Run Configurations, then click
Run to watch the ferry in Qtenv. The simulation clock starts at 8:00 AM. The
included trace `ferry-route-90min.bm` (next to the scenario INI) demonstrates a
30-minute crossing: depart at 8:00, wait at the far end, depart back at 9:00,
and arrive at 9:30. This 90-minute demo does not run through 8:00 PM.

The trace is one line of numbers. Read each group of four as
`time-in-seconds x-in-metres y-in-metres z-in-metres`:

```text
0 0 0 -5  1800 6500 0 -5  3600 6500 0 -5  5400 0 0 -5
```

For example, `1800 6500 0 -5` means “at 30 minutes, be at the far endpoint.”
The simulator moves the ferry evenly between each pair of positions. Two
consecutive groups with the same position mean it waits there. In this example
simulation time 0 represents 8:00 AM; 3600 seconds represents 9:00 AM.

The demo stops at `5400s` (90 minutes). The trace path is resolved relative to
the HarbourProtection INI file, so it works from either the repository root or
the `simulations` directory. From the repository root, run it in Cmdenv with:

```sh
opp_env run inet-4.6.0 -c 'src/omnetpp_dbg -u Cmdenv -n simulations:src:../inet-4.6.0/src -f simulations/HarbourProtection/omnetpp.ini -c HarbourFerry90MinuteDemo -r 0 --result-dir=/tmp/harbour-ferry-90min'
```

The run creates `.sca` and `.vec` result files in the selected result
directory. The log prints each ferry departure and its direction. The `.vec`
file contains minimum-SNIR samples; the `.sca` file contains per-node
`interferenceDetected` and alert-generation counts.

To watch the ferry, open the project's `HarbourProtection/omnetpp.ini` in the
OMNeT++ IDE, select `HarbourFerry90MinuteDemo`, choose Qtenv, and click Run.
You can also start it from a terminal by changing `-u Cmdenv` to `-u Qtenv`
in the command above.

The repository does not include a ferry timetable. Before selecting the
full-schedule configuration, place the user timetable at
`simulations/HarbourProtection/ferry-route.bm` (or change the configured trace path). The
90-minute demo has its own included trace and can be run immediately.

Version-matched API sources checked 2026-11-11 against installed INET 4.6.0:
[`BonnMotionMobility.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/single/BonnMotionMobility.cc),
[`NoiseSource.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/noise/NoiseSource.cc),
[`NoiseTransmitter.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/noise/NoiseTransmitter.cc),
[`NoiseTransmission.h`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/noise/NoiseTransmission.h),
[`RadioMedium.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/medium/RadioMedium.ned),
and [INET's transmission-medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html).

### Verification record (2026-11-11)

Built with OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0 using
`opp_env run inet-4.6.0 -c "make -C src MODE=debug -j2"`. Network construction
and Cmdenv runs completed for the existing static configuration and both
ferry cases. The ferry checks used run 0 and the project's declared seeds
`12345` and `12346`, with a temporary synthetic trace at
`/tmp/ferry-route-check.bm`: outbound from 0 to 100 s, a 20 s endpoint wait,
then inbound from 120 to 220 s. This trace exercises timing and direction; it
is not a proposed timetable or retained project input.

The two command-line runs used `opp_env run inet-4.6.0 -c 'cd simulations &&
../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f
/tmp/ferry-check.ini -c FerryNoise -r 0 --result-dir=/tmp/ferry-noise-check'`
and the same command with `-c FerryQuiet` and
`--result-dir=/tmp/ferry-quiet-zero`. The temporary INI overlay included the
project HarbourProtection INI and supplied the `/tmp` trace path. The static
network construction check used `HarbourClear`, run 0, with a 1 s stop time.

The scheduled case completed to 221 s and logged both crossings at the trace
times. Its result files recorded minimum-SNIR vectors, passive alert counters,
and PHY-error events at multiple receivers. For each battery, the new
`interferenceDetected` count equaled `framesPhyErrorDropped` (counts ranged
from 0 to 4); the two metrics share a trigger and must not be added together.
The event log showed passive detections at battery indices 0 at 1 s, 3/4/5 at
91 s and 121 s, 2/6 at 181 s, and 0 at 211 s. These are the existing 30 s
listening-window check times, not exact continuous threshold-crossing times.
The terminal received one alert in this run; the per-node app counters are the
record of local generation, while acoustic delivery can fail.
The zero-power quiet control used the same route and completed to 221 s.
These runs demonstrate construction and collection behavior only; they do not
establish that every PHY error was caused by ferry noise or validate a real
harbour timetable. The scheduled result files and trace were temporary under
`/tmp` and are not archived in the repository.

Qtenv visual inspection of the moving vessel and interference is pending.
The full-day timetable remains user-authored; the included 90-minute demo is
not a substitute for the 8:00 AM–8:00 PM schedule.

### 90-minute demo verification (2026-11-11)

Built with OMNeT++ 6.4.0 / INET 4.6.0 and ran `HarbourFerry90MinuteDemo`,
run 0, using the project seeds `12345` and `12346`. The command above completed
at 5400 s and wrote `.sca`, `.vec`, and terminal CSV results to
`/tmp/harbour-ferry-final`. The final log contained no errors and confirmed
the outbound segment began at 0 s, the return began at 3600 s, and the ferry
reached the other endpoint at 5400 s. The terminal received 107 packets.
Result files contain per-node counters and minimum-SNIR vectors.

The demo sets INET's `sameTransmissionStartTimeCheck` to `"ignore"` because
the 9:00 departure coincides exactly with an existing periodic status
transmission. This is scoped to the demo so the intended overlap is modeled
instead of aborting the run. Qtenv visual inspection remains pending.
The 20-second Qtenv startup check loaded the NED files and INET image assets;
it was stopped before an interactive visual inspection.
