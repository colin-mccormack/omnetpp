# Acoustic Battery Network

The acoustic baseline models water as one shared INET `UnderwaterRadioMedium`, extending `UnitDiskRadioMedium`. Each battery and acoustic-enabled router owns a `GenericUnitDiskRadio` registered with that medium. When a battery transmits, INET broadcasts it directly from that sender radio to every in-range receiver; there is no custom central channel or direct acoustic NED connection.

Each battery owns a local outbound queue and a fixed 125 ms TDMA slot derived from its vector index (a through g). A report or relay frame waits in that battery's own queue until its next slot. Every receiver gets an in-range broadcast copy, but only the battery named by routeMap forwards it; only the intended gateway converts it to UDP. Other copies are recorded as ignored. The static paths are b-a-r1, g-r2, c-r2, and d/e/f-r3; INET then forwards accepted UDP reports through r1-r2-r3-terminalHost.

The medium uses INET's `communicationRange` filter. It therefore sends broadcast candidates only to radios within the configured 1 km communication range. This keeps Qtenv's dashed direct-delivery animation from drawing out-of-range candidate paths; it does not turn the acoustic broadcast into point-to-point communication.

`StatusReport` frames contain a 20 B application payload every 20 s, starting at zero. GenericRadio adds its required 8-bit PHY header while the signal is on the medium; at 5 kbps the physical transmission lasts 33.6 ms, within the 125 ms slot. Each battery has an independently configurable outgoing-frame PER. The abstract battery lifetime is 30 days; expiry disables generation and relay forwarding.

The recorded metrics include per-battery generated, locally queued, locally transmitted, forwarded, PER-dropped, and ignored-copy counters; gateway accepted/forwarded/ignored counters; terminal-host UDP receipts; and expiry counters. The current INET-medium smoke run delivered 12/12/18 reports at r1/r2/r3 and 42 UDP reports to terminalHost. Qtenv verification remains pending.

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
acoustic frames are named Report source#sequence: sender->nextHop; INET's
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
