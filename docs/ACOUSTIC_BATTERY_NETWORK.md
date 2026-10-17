# Acoustic Battery Network

The current acoustic baseline uses one shared INET scalar radio medium for continuous obstruction noise and battery-to-gateway packet transmissions. Battery and acoustic-enabled router endpoints use `ApskScalarRadio`; the obstruction has an INET `NoiseSource` registered with the same medium at 510 Hz center frequency and 980 Hz bandwidth. Packet radios use a 10 kHz carrier and 10 kHz bandwidth, so the source remains active in the medium but is outside the packet channel. Radio path loss uses the radio carrier; the 500 Hz `effectiveFrequency` remains for passive source-level estimates. Ethernet remains wired through r1-r2-r3 to `terminalHost`.

Each battery has a local outbound queue and fixed 200 ms TDMA slot derived from its vector index (a through g). Status reports and positive-detection alerts share the queue. Every radio-delivered copy independently faces the explicit 0.5 receiver-side PER before next-hop filtering. The intended receiving battery or gateway makes its own decision on each hop; PHY reception errors caused by overlapping packet arrivals can add losses. This PER does not affect Ethernet.

`AcousticNodeStatus` carries the battery ID and simulation send time in a modeled 20 B payload every 1200 s. Passive alerts are generated only after positive listening checks and share the same TDMA queue. Their fixed 62 B modeled payload stores battery and estimated source coordinates and range as integer metres (rounded to the nearest metre), time in milliseconds, TTL in seconds, received level in 0.1 dB units, horizontal bearing counterclockwise from +x in unsigned 0.01 degree units, and elevation above horizontal in signed 0.01 degree units. Adding the configured 1-byte radio header gives a 63 B frame, below the 64 B limit; at 5 kbps it occupies 100.8 ms of a 200 ms slot. Battery expiry stops status generation, detection alerts, and relay forwarding.

## Historical verification: active sonar prototype (superseded)

When a battery transmits any acoustic frame, its `AcousticSonarApp` checks the configured stationary point target against that battery's `communicationRange`. A target at or inside the range produces a deterministic echo. The modeled round-trip time is `2 × distance / soundSpeed` plus one exponential extra delay for each leg, each using the existing `radioMedium.propagation.meanExtraDelay`. The battery converts the round-trip time to range and subtracts the expected positive range bias from the two delays; residual Poisson variation is measurement noise. It adds bearing error sampled uniformly from `-sonarBearingError` to `+sonarBearingError`. The internal echo message carries measured range, bearing, and ping time to the battery application. Coordinates read from the configured obstruction module are simulation ground truth used only to synthesize those measurements. They are never included in echo messages or sent to the terminal. Each alert aggregates echoes since the prior alert into a count, mean measured range, mean ping time, and mean per-ping coordinate estimate derived from the battery's own location, measured range, and measured bearing. This fixed summary keeps the modeled alert payload at 64 B regardless of the number of pings.

The initial obstruction is configured at `(6200 m, 0 m)`, the sonar range is each battery's 1 km `communicationRange`, sound speed is 1500 m/s, and bearing error is ±2 degrees. This is an application-level point-target model: it does not simulate reflected radio waveforms, object dimensions, material reflectivity, or target motion. INET carries the alert chunks through the existing acoustic and UDP paths; the custom sonar module supplies the missing reflection and sensor behavior. The target's coordinates are known only to the simulator's reflection model, the same way a test fixture supplies ground truth; battery reports contain sensor-derived estimates.

The obstruction uses INET 4.6.0's installed `misc/containership` icon. `canvasX` and `canvasY` only place the icon on the Qtenv canvas: `canvasX = originX + x × scale`, `canvasY = originY − y × scale`. The named origin and scale match the battery projection; y is subtracted because canvas pixels grow downward. Sonar and mobility still use physical x/y in metres. At the default `(6200 m, 0 m)` target, the display position is about `(1123, 600)` pixels. `AcousticSonarLocalization` places it within 1 km of batteries d, e, and f. `AcousticSonarAtRange`, `AcousticSonarInsideRange`, and `AcousticSonarOutsideRange` place the target respectively at, 1 m inside, and 1 m outside battery e's 1 km sonar limit. Reference: [OMNeT++ 6.4 Simulation Manual, Display Strings](https://docs.omnetpp.org/6.4/manual/#sec:graphics:display-strings), sections 8.4.7–8.4.8; INET 4.6.0 installed image `images/misc/containership.png` (checked 2026-10-07).

The historical terminal grouped active-sonar alert summaries by mean ping time within a configured 1 s `correlationWindow`, then combined per-battery coordinate estimates. That behavior and the evidence below describe the superseded active-sonar prototype, not the current passive listener.

Verified the sonar implementation on 2026-10-07 with OMNeT++ 6.4.0 / INET 4.6.0. `AcousticSonarLocalization`, run 0 / seed 12345 / 65 s, detected four echoes each at d/e/f. The sink emitted estimates `(6204.34 m, -1.94 m)` and `(6206.54 m, -0.78 m)`, both within 10 m of `(6200 m, 0 m)`. The exact-range and 1 m-inside scenarios each recorded four detections at battery e and zero at d/f; the 1 m-outside scenario recorded zero at e/d/f. The report-loss scenario still detected four locally at each in-range battery but had no sink estimate at packet error rate 1. The multi-node scenario detected four echoes each at d/e/f and emitted two estimates using two reports from two batteries; estimates were within 11 m of `(6500 m, -100 m)`. These runs verify detection bounds, repeated detections summarized in alerts, report loss, and multi-node estimate correlation. They do not verify an exact 1 s boundary case. Qtenv launched, loaded the network and image libraries, and showed no startup error; the icon's final rendered placement has not been visually inspected in a screenshot. Results were written under `/tmp/omnetpp-sonar-display` and `/tmp/omnetpp-AcousticSonar*-display`.

These historical active-sonar runs used run 0, seed 12345, 65 s, and Cmdenv. Their configurations and results are retained for provenance and do not verify the passive model.

Version-matched references accessed 2026-10-07: OMNeT++ 6.4 [`cSimpleModule::scheduleAt()` API](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cSimpleModule/) for scheduled echo-return and correlation events; INET 4.6.0 [Working with Packets](https://inet.omnetpp.org/docs/developers-guide/ch-packets.html) for typed `FieldsChunk` alert payloads.

## Current passive-acoustic model

The target starts one continuous 20–1000 Hz noise transmission at simulation time zero. The scalar radio medium's `NoiseSource` uses a 510 Hz center frequency and 980 Hz bandwidth; 500 Hz is the effective frequency used by the path-loss and sensor-level calculations. Battery sensors evaluate each completed one-second window at t=1, 31, 61 s, and so on. A positive check queues one alert immediately; no alert is generated for a negative check. The sensor reads the source and battery positions from INET `IMobility`, so the measurement uses the same configured 3D positions as the radio medium. The window represents a level measurement over the continuous source rather than simulated waveform samples or a hardware-calibrated hydrophone array.

For 3D distance `r = sqrt(dx² + dy² + dz²)` metres, modeled transmission loss is `10 k log10(max(r, 1)) + alpha(f) r/1000` dB, with `k=2` and Thorp absorption `alpha` evaluated at 0.5 kHz. Received level is target source level minus this loss. Detection requires both distance at or below the configurable sensing radius and received level at or above `max(110 dB, 90 dB ambient + 20 dB margin)`. The sensor estimates slant range by inverting the modeled loss, horizontal bearing counterclockwise from +x, and elevation above horizontal from vertical versus horizontal separation. Both angular measurements receive independent uniform ±2 degree error.

Each alert reports the battery-relative point estimate computed from slant range, horizontal bearing, and elevation. The terminal combines the reported x/y/z coordinates using detection-count weights and records a 3D RMS spread across the contributing battery estimates. The fields encode z in integer metres and elevation in signed centidegrees; x/y apply the horizontal component of slant range. Source coordinates are used only to synthesize noisy sensor readings and are not copied directly into alerts.

### 3D coordinates and Qtenv view

INET 4.6.0 `StationaryMobility` supplies `initialX`, `initialY`, and `initialZ`. The INI file configures the example sea surface at z=0 m, batteries and acoustic gateways at the seabed (z=−100 m), and the source at z=−5 m. These are illustrative coordinates, not site measurements. The radio medium uses these 3D mobility positions for acoustic radio propagation; the passive sensor reads the same mobility positions for its 3D distance.

Qtenv remains a top-down 2D view. Battery and gateway labels show their z coordinate. The coverage overlay shows the horizontal cross-section of each detection sphere at the source depth, centered at that battery's configured x/y position, and a 100 m by 20 m schematic outline marks the ship footprint; its 10 m draft is stated in the ship label. The visualizer draws after INET's final initialization stage so it reads the batteries' configured mobility positions instead of their default pre-initialization coordinates. This uses OMNeT++ 6.4's [multi-stage initialization](https://docs.omnetpp.org/6.4/manual/index#sec:sim-lib:initialization) and the [INET 4.6 initialization-stage definitions](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/common/InitStages.h). The dimensions are visual aids only and do not change propagation or detection. This display is not a 3D scene and does not model surface/seabed boundaries or obstruction shadowing.

`AcousticPassiveVerticalInsideRadius` and `AcousticPassiveVerticalOutsideRadius` place a battery directly below the source with 95 m vertical separation and configure radii of 96 m and 94 m, respectively. They check that vertical distance alone affects the 3D range decision. `AcousticPassiveOutsideRadius` also inherits the example source/battery depths, so its separation includes both horizontal and vertical components.

The level-to-power conversion uses seawater density 1025 kg/m³, sound speed 1500 m/s, and a normalized 1 m² receiver aperture. The default 183 dB re 1 μPa target level corresponds to about 1.2977 W in this radio-power representation. The shared scalar background-noise power is -61.87 dBm. Current packet radios use a 10 kHz carrier and bandwidth, 5 mW transmit power, -57.87 dBm sensitivity and energy-detection thresholds, and a 4 dB SNIR threshold. These conversions and source levels are simulation assumptions, not validated equipment characteristics. The 5 kbps bitrate and 200 ms TDMA slots are abstract settings, not evidence of a modem operating in this acoustic band.

`AcousticPassiveOverlap` puts battery a at `(0 m, 500 m)`, battery b at `(0 m, 1000 m)`, and the stationary source at `(0 m, 750 m)`. Both batteries have a 250 m horizontal offset and 95 m vertical separation, so each should detect every positive listening check. `AcousticPassiveOutsideRadius` gives battery a a 1001 m horizontal offset plus 95 m vertical separation (about 1005.5 m slant range). `AcousticPassiveBelowThreshold` lowers source level to the 90 dB ambient level. `AcousticPassivePacketDelivery` retains the explicit 0.5 PER on each acoustic reception hop.

### Passive-model verification, 2026-10-13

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
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarborProtection/omnetpp.ini -c AcousticPassiveVerticalInsideRadius -r 0 --result-dir=/tmp/omnetpp-3d-vertical-inside'
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarborProtection/omnetpp.ini -c AcousticPassiveVerticalOutsideRadius -r 0 --result-dir=/tmp/omnetpp-3d-vertical-outside'
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarborProtection/omnetpp.ini -c AcousticPassiveOverlap -r 0 --result-dir=/tmp/omnetpp-3d-overlap'
opp_env run inet-4.6.0 -c 'cd simulations && timeout 20s ../out/clang-debug/src/omnetpp_dbg -u Qtenv -n .:../src:../../inet-4.6.0/src -f HarborProtection/omnetpp.ini -c AcousticBattery -r 0 --result-dir=/tmp/omnetpp-3d-qtenv'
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
  `../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f harborprotection/omnetpp.ini -c AcousticBatterySmoke`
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
- Result files are in the ignored simulation result directories
  `harborprotection/results-per0-final`, `results-per1-final`, and
  `results-perhalf-final` under `simulations/harborprotection/harborprotection`.
  Qtenv was not exercised; GUI inspection remains pending.

API provenance for the shared medium lookup: OMNeT++ 6.4.0
`cComponent::findModuleByPath()` and `cComponent::hasPar()`; official API
reference: https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cComponent/,
accessed 2026-09-30. The relative `^.^.radioMedium` path resolves from both
battery and gateway applications in the verified network.


## Historical verification: typed status and active-sonar alert packets

The message compiler generates `AcousticNodeStatus` and `AcousticNodeAlert` as INET `FieldsChunk` classes. Status chunks have a modeled length of 20 B; alerts have a fixed modeled length of 64 B, including the sonar summary. Both retain their typed fields through the acoustic frame and UDP payload. Battery IDs use the existing `a`–`g` route-map IDs; alert coordinates use the battery's configured physical `x`/`y`; alert lifetime is `max(0, batteryLifetime - simTime())` in seconds. `AcousticTerminalSink` subclasses INET's `UdpSink`, checks the received chunk type, and records separate terminal counters.

Verified 2026-09-30 with OMNeT++ 6.4.0 and INET 4.6.0, run 0, seed `12345`:

- Build: `opp_env run inet-4.6.0 -c 'cd /home/opp_env/default_workspace/workspace/omnetpp && make -C src MODE=debug -j2'` succeeded after generating the ignored Makefile with `opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg` from `src`.
- `AcousticPacketTypes` ran in Cmdenv to 1201 s with `radioMedium.packetErrorRate = 0`. Every battery generated 2 statuses and 41 alerts. Gateways accepted status/alert counts of 3/80 at r1, 4/80 at r2, and 6/85 at r3. The terminal received 13 statuses and 245 alerts (258 packets total); its recorded payload total was 15,940 B, equal to `13 × 20 B + 245 × 64 B`. The explicit application-side receiver PER-drop count was zero. INET radio reception also recorded erroneous receptions with PER zero, so terminal receipts are below generation; the scenario verifies type preservation and counters, not lossless delivery.
- `AcousticPacketExpiry` ran to 65 s with each battery lifetime set to 60 s. Every battery recorded one expiry, one generated status, and two generated alerts; no stream generated packets after expiry.
- Qtenv loaded the NED model and images under the available display session. The launch was stopped after 15 s because the interactive window cannot be inspected through this environment; visual inspection of packet animation and labels remains pending.
- Result files: `simulations/HarborProtection/results/AcousticPacketTypes-#0.sca` and `AcousticPacketExpiry-#0.sca`.

The implementation uses the installed INET 4.6.0 packet chunk and `UdpSink::processPacket()` APIs. Version references: [INET 4.6.0 Working with Packets](https://inet.omnetpp.org/docs/developers-guide/ch-packets.html), accessed 2026-09-30; [OMNeT++ 6.4 API reference](https://docs.omnetpp.org/6.4/api/), accessed 2026-09-30. The message compiler generated the typed chunks successfully with the installed OMNeT++ 6.4.0 toolchain.


## Exponential acoustic propagation delay

The acoustic radio medium uses `underwaterharbor.propagation.RandomPropagation`, which extends INET 4.6.0 `ConstantSpeedPropagation`. It adds an exponential delay with mean `*.radioMedium.propagation.meanExtraDelay = 1ms` to the distance-based propagation time. The NED parameter defaults to `0s` and rejects negative values. A zero mean skips the RNG draw. Nonzero draws use the propagation module's default local RNG (index 0) and the existing `seed-0-mt = 12345` policy.

INET 4.6.0 `RadioMedium::addTransmission()` calls `computeArrival()` synchronously for each registered receiver. `RandomPropagation` caches the draw by transmission ID for the current simulation time, so every receiver of that transmission uses the same extra delay. The implementation adds that delay to both ends of the arrival interval and both propagation-time values; the interval duration is preserved. This sharing and duration property was checked against the installed INET 4.6.0 source and the implemented arrival arithmetic.

`RandomPropagation` emits one `EV_INFO` line for every computed receiver arrival. Each line shows the transmission ID, distance-based start/end propagation times, sampled extra delay, total start/end propagation times, and final arrival interval. For visible Cmdenv output, use `--cmdenv-express-mode=false`; log messages go to standard output. For example, the smoke run showed tx `0` with a distance-based delay of `333.333 ms`, an added delay of `3.13064 ms`, and a total propagation delay of `336.464 ms`; other receiver lines for tx `0` showed the same added delay. This is per-receiver logging, so long runs produce many lines.

Verified 2026-10-06 with OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. The debug Makefile was regenerated from `src` with `opp_makemake -f --deep -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg`, then built with `make MODE=debug -j2`, inside `opp_env run inet-4.6.0`. Simulation commands were run from `simulations` inside the same environment:

- 1 ms run: `../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f HarborProtection/omnetpp.ini -c AcousticBatterySmoke -r 0 --result-dir=/tmp/omnetpp-poisson-run1`; repeated with result directory `/tmp/omnetpp-poisson-repeat`.
- Visible arrival logging: same command with result directory `/tmp/omnetpp-arrival-log` and `--cmdenv-express-mode=false`; stdout captured in `/tmp/omnetpp-arrival-log.out`.
- Zero mean: same command with `--result-dir=/tmp/omnetpp-poisson-zero --**.radioMedium.propagation.meanExtraDelay=0s`.
- Constant-speed baseline: same command with `--result-dir=/tmp/omnetpp-poisson-baseline --**.radioMedium.propagation.typename=ConstantSpeedPropagation`.
- Negative mean: same command with `--result-dir=/tmp/omnetpp-poisson-negative --**.radioMedium.propagation.meanExtraDelay=-1ms`.
- `AcousticBatterySmoke`, run 0, seed `12345`, mean `1ms`: completed at 120 s after 2230 events. Repeating the run produced identical scalar records and vector data records (run metadata excluded).
- Zero-mean check: `AcousticBatterySmoke` with `meanExtraDelay = 0s` completed after 2140 events. Its scalar and vector data records matched a run using INET `ConstantSpeedPropagation` with the same configuration and seed.
- Invalid input: `meanExtraDelay = -1ms` was rejected during initialization with the expected nonnegative-value error.
- Run outputs were written under `/tmp/omnetpp-poisson-run1`, `/tmp/omnetpp-poisson-repeat`, `/tmp/omnetpp-poisson-zero`, and `/tmp/omnetpp-poisson-baseline`. Qtenv was not exercised; visual GUI inspection remains pending.

Version-matched references, accessed 2026-10-06: OMNeT++ 6.4 [`cComponent::exponential(SimTime, rng)` API](https://docs.omnetpp.org/6.4/api/classomnetpp_1_1cComponent/), [random number generation manual](https://docs.omnetpp.org/6.4/manual/#sec:random-numbers), and [logging manual](https://docs.omnetpp.org/6.4/manual/#sec:logging); INET 4.6.0 [`ConstantSpeedPropagation.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/propagation/ConstantSpeedPropagation.cc) and [`RadioMedium.cc`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/medium/RadioMedium.cc).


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

## Coverage overlay initialization fix, 2026-10-14

The coverage module previously read battery mobility positions during its own one-stage initialization. Since the network compound module initializes before its child modules, the mobility modules could still report default coordinates, stacking otherwise distinct rings. The visualizer now uses INET multi-stage initialization and draws at `INITSTAGE_LAST`, after stationary mobility positions are set and before Qtenv opens. It still draws one top-down circle per battery using the 3D detection sphere's horizontal cross-section at source depth.

Rebuilt successfully with OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. `AcousticBattery`, run 0 / seed 12345, completed in Cmdenv with a 1 s stop time. Qtenv launched `AcousticBattery` and created output files under `/tmp/omnetpp-coverage-qtenv`; the canvas itself was not captured for visual inspection, so visible ring placement remains pending. `git diff --check` passed. Initialization behavior is based on the OMNeT++ 6.4 [multi-stage initialization manual](https://docs.omnetpp.org/6.4/manual/index#sec:sim-lib:initialization) and INET 4.6.0 [`InitStages.h`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/common/InitStages.h), checked 2026-10-14.
