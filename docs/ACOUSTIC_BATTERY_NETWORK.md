# Acoustic Battery Network

The acoustic baseline models water as one shared AcousticMedium. When a battery transmits, the medium broadcasts a delayed copy to every other battery and cable-backbone gateway within the configured 1 km range. The medium owns no TDMA slots, transmission queues, routing choices, or PER decisions.

Each battery owns a local outbound queue and a fixed 125 ms TDMA slot derived from its vector index (a through g). A report or relay frame waits in that battery's own queue until its next slot. Every receiver gets an in-range broadcast copy, but only the battery named by routeMap forwards it; only the intended gateway converts it to UDP. Other copies are recorded as ignored. The static paths are b-a-r1, g-r2, c-r2, and d/e/f-r3; INET then forwards accepted UDP reports through r1-r2-r3-terminalHost.

`StatusReport` frames are 20 B every 20 s, starting at zero. Each battery has an independently configurable outgoing-frame PER. The abstract battery lifetime is 30 days; expiry disables generation and relay forwarding.

The recorded metrics include per-battery generated, locally queued, locally transmitted, forwarded, PER-dropped, and ignored-copy counters; medium broadcasts, delivered copies, and ignored copies; gateway accepted/forwarded/ignored counters; terminal-host UDP receipts; and expiry counters. AcousticBatterySmoke, run 0, seed 12345, completed in Cmdenv on 2026-09-22: the medium broadcast 49 frames and delivered 86 in-range copies, 37 of which were not intended for the receiving node. The intended gateways accepted and forwarded 12/12/18 reports for r1/r2/r3, and terminalHost received 42 UDP reports. Qtenv verification remains pending.

Sources: OMNeT++ 6.4.0 and INET 4.6.0 installed sources; [OMNeT++ documentation](https://omnetpp.org/documentation/) and the installed OMNeT++ 6.4 Simulation Manual (NED conditional/loop connections and display-string vector arrangement), accessed 2026-09-22.

## Static-route validation and Qtenv status

AcousticMedium validates the shared routeMap before the first event. Every
battery must use the same complete map. Each route must be loop-free, use only
batteries or the configured gateways (`r1`, `r2`, `r3`), remain within the
configured acoustic range, terminate at a gateway, and have the minimum summed
one-way acoustic propagation distance among all range-valid paths. Because the
propagation speed is global and constant, minimizing distance is equivalent to
minimizing `sum(distance / propagationSpeed)`.

The Qtenv display refreshes labels without changing model state. Batteries show
their ID, alive/expired state, next hop, local queue depth, and transmission
counts. The water-medium label shows broadcast and copy totals, and gateways
show accepted, UDP-forwarded, and ignored copies. Animated acoustic frames are
named Report source#sequence: sender->nextHop.

Verification completed on 2026-09-22 with OMNeT++ 6.4.0 and INET 4.6.0:

- Build: `opp_env run inet-4.6.0 -c 'cd /home/opp_env/default_workspace/workspace/omnetpp && make MODE=debug -j2'`.
- Smoke run: from `simulations`, execute
  `../src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f harborprotection/omnetpp.ini -c AcousticBatterySmoke`
  inside the INET 4.6.0 `opp_env` environment. Run 0, seed `12345`, reached
  120 s with 49 broadcasts, 86 receiver copies, 37 ignored copies, zero PER
  drops, gateway receipts of 12/12/18 for r1/r2/r3, and 42 terminal UDP receipts.
- AcousticInvalidNonMinimalRoute was rerun after the medium refactor and stopped
  at initialization with the expected shortest-route rejection. The out-of-range,
  loop, and unknown-gateway configurations were verified before this refactor
  and have not yet been rerun against AcousticMedium.

WSLg/Qtenv rendering has not been exercised for this change. To verify it,
launch the same `AcousticBatterySmoke` command in Qtenv, inspect all seven
battery labels and the water-medium/gateway labels, then step or run slowly
enough to observe named acoustic frames broadcast through the water and into the cable
backbone. This remains pending because no human GUI inspection was performed.

Sources: installed OMNeT++ 6.4.0 `cSimpleModule::refreshDisplay()` API and
display-string API; [OMNeT++ documentation index](https://omnetpp.org/documentation/),
version 6.4, accessed 2026-09-22; [INET 4.6 transmission-medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html),
version 4.6.0, accessed 2026-09-22.
