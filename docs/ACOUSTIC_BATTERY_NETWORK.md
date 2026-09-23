# Acoustic Battery Network

The acoustic baseline uses a 5 kbps, 125 ms round-robin TDMA channel. It has configured fixed hops `b-a-r1`, `g-r2`, `c-r2`, and `d/e/f-r3`. Each receiving router's `AcousticGatewayApp` immediately converts the acoustic status frame to UDP addressed to `terminalHost`; INET forwards that UDP traffic over `r1-r2-r3-terminalHost`. Battery IDs are derived from the vector index (`0=a`, `1=b`, etc.); the shared `routeMap` parameter contains the fixed routing table.

`StatusReport` frames are 20 B every 20 s, starting at zero. Each battery has an independently configurable outgoing-frame PER. The abstract battery lifetime is 30 days; expiry disables generation and relay forwarding.

The recorded metrics are generated, queued, transmitted, forwarded, PER-dropped, gateway-received, terminal-host UDP received, and expiry counters. `AcousticBatterySmoke`, run 0, seed `12345`, completed in Cmdenv on 2026-09-22: every battery generated 7 reports; 48 acoustic transmissions completed before the 120 s cutoff; `r1/r2/r3` gateways received and forwarded `12/12/18`; and `terminalHost` received 42 UDP reports. The seven reports generated at exactly 120 s are not all delivered before the stop condition. Qtenv verification remains pending.

Sources: OMNeT++ 6.4.0 and INET 4.6.0 installed sources; [OMNeT++ documentation](https://omnetpp.org/documentation/) and the installed OMNeT++ 6.4 Simulation Manual (NED conditional/loop connections and display-string vector arrangement), accessed 2026-09-22.
