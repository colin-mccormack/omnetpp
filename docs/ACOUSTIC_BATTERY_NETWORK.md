# Acoustic Battery Network

The acoustic baseline models water as one shared INET `UnderwaterRadioMedium`, extending `UnitDiskRadioMedium`. Each battery and acoustic-enabled router owns a `GenericUnitDiskRadio` registered with that medium. When a battery transmits, INET broadcasts it directly from that sender radio to every in-range receiver; there is no custom central channel or direct acoustic NED connection.

Each battery owns a local outbound queue and a fixed 125 ms TDMA slot derived from its vector index (a through g). A report or relay frame waits in that battery's own queue until its next slot. Every receiver gets an in-range broadcast copy, but only the battery named by routeMap forwards it; only the intended gateway converts it to UDP. Other copies are recorded as ignored. The static paths are b-a-r1, g-r2, c-r2, and d/e/f-r3; INET then forwards accepted UDP reports through r1-r2-r3-terminalHost.

The medium uses INET's `communicationRange` filter. It therefore sends broadcast candidates only to radios within the configured 1 km communication range. This keeps Qtenv's dashed direct-delivery animation from drawing out-of-range candidate paths; it does not turn the acoustic broadcast into point-to-point communication. The shared `radioMedium.packetErrorRate` parameter applies an independent reception-loss decision to every in-range radio copy before next-hop filtering. This explicit PER does not affect the Ethernet backbone.

`AcousticNodeStatus` carries the battery ID and simulation send time in a modeled 20 B payload every 1200 s. `AcousticNodeAlert` carries the battery ID, send time, physical x/y coordinates in metres, and remaining battery lifetime in seconds in a modeled 64 B payload every 30 s. Both streams start at simulation time zero and share the per-battery TDMA queue. At 5 kbps, the modeled payload transmission times are 32 ms and 102.4 ms; the radio adds its required 8-bit PHY header. The shared underwater PER is configurable once on the radio medium and applies at each receiving battery or acoustic gateway. A relayed frame faces a separate decision at each hop. The abstract battery lifetime is 30 days; expiry disables generation and relay forwarding.

The recorded metrics include per-battery total and per-type generation/forwarding counts, locally queued and transmitted counts, receiver-PER-dropped-copy and ignored-copy counts, and expiry events; gateways record total and per-type accepted/UDP-forwarded counts as well as receiver-PER drops and ignored copies; the terminal records total and per-type UDP receipts.

Sources: OMNeT++ 6.4.0 and INET 4.6.0 installed sources; [OMNeT++ documentation](https://omnetpp.org/documentation/) and the installed OMNeT++ 6.4 Simulation Manual (NED conditional/loop connections and display-string vector arrangement), accessed 2026-09-22.

## Static routes and Qtenv status

The explicit routeMap in omnetpp.ini is the routing policy. It is intentionally
not optimized or recalculated by the model: each battery reads only its own
configured next hop. Update that one configuration value when the intended
closest route changes.

Battery `x` and `y` values in `omnetpp.ini` are the single source of truth for
physical radio placement and Qtenv placement. To move a battery, edit only its
two coordinates, for example `*.battery[2].x = 3200m` and
`*.battery[2].y = -500m`. Gateway `acousticX` and `acousticY` use the same
rule. The model projects metres onto the 2200 by 1400 Qtenv canvas during initialization;
this changes only presentation, not radio propagation or routing.

Battery and router mobility do not rewrite their projected display positions.
Their x/y and acousticX/acousticY coordinates remain the physical positions
used by the radio medium, while the projection places every acoustic node in
the blue canvas and keeps the router icons aligned with the backbone row at
Qtenv y=600.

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
their ID, alive/expired state, next hop, local queue depth, and transmission
counts. Gateways show accepted, UDP-forwarded, and ignored copies. Animated
acoustic frames are named Status or Alert source#sequence: sender->nextHop; INET's
normal radio animation shows direct sender-to-receiver broadcasts.

Verification completed on 2026-09-23 with OMNeT++ 6.4.0 and INET 4.6.0:

- Build: `opp_env run inet-4.6.0 -c 'cd /home/opp_env/default_workspace/workspace/omnetpp && make MODE=debug -j2'`.
- Smoke run: from `simulations`, execute
  `../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f harborprotection/omnetpp.ini -c AcousticBatterySmoke`
  inside the INET 4.6.0 `opp_env` environment. Run 0, seed `12345`, reached
  120 s with zero PER drops, gateway receipts of 12/12/18 for r1/r2/r3, and
  42 terminal UDP receipts. Battery a forwarded six reports from b in its own TDMA slots.

WSLg/Qtenv rendering has not been exercised for this change. To verify it,
launch the same `AcousticBatterySmoke` command in Qtenv, inspect all seven
battery labels and the gateway labels, then step or run slowly enough to
observe direct in-range radio broadcasts and frames entering the cable
backbone. This remains pending because no human GUI inspection was performed.

Sources: installed OMNeT++ 6.4.0 `cSimpleModule::refreshDisplay()` API and
display-string API; installed INET 4.6.0 `GenericRadio.cc`,
`GenericTransmitter.ned`, and `UnitDiskRadioMedium.ned`; [OMNeT++ 6.4
documentation](https://docs.omnetpp.org/6.4/), accessed 2026-09-23; [INET 4.6
transmission-medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html),
accessed 2026-09-23.


## Shared receiver-side underwater PER verification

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


## Typed status and alert packet verification

The message compiler generates `AcousticNodeStatus` and `AcousticNodeAlert` as INET `FieldsChunk` classes. Each generated chunk has a fixed modeled length of 20 B or 64 B and retains its typed fields through the acoustic frame and UDP payload. Battery IDs use the existing `a`–`g` route-map IDs; alert coordinates use the battery's configured physical `x`/`y`; alert lifetime is `max(0, batteryLifetime - simTime())` in seconds. `AcousticTerminalSink` subclasses INET's `UdpSink`, checks the received chunk type, and records separate terminal counters.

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
