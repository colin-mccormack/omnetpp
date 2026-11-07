# INET Ethernet Baseline

## Change record

- Model: `HarbourProtectionNetwork`
- Objective: replace the custom cable forwarding baseline with an INET 4.6.0
  IPv4/Ethernet network that can later be extended with acoustic interfaces.
- Topology: `r1 -- r2 -- r3 -- terminalHost`; each link is INET `Eth100M`.
- Workload: `r1` sends ten 20 B UDP datagrams to `terminalHost` every 60 s,
  beginning at 0 s. `terminalHost` uses `UdpSink` on UDP port 5000.
- Run controls: 660 s simulation limit, 0 s warm-up, seed `12345`.
- Metrics: `UdpBasicApp.packetSent` and `UdpSink.packetReceived` counters
  (packets), plus `UdpSink.endToEndDelay` (s). The acceptance expectation is
  ten sends, ten receives, and no application-level loss.

## Acoustic extension boundary

`AcousticReadyRouter` extends INET `Router` and provides an inactive
`acoustic[]` gate vector with a zero default size. It does not model an
acoustic PHY, MAC, propagation medium, underwater channel, or battery energy
consumption. Enabling this boundary is unsupported until those components and
their validation criteria are separately specified.

## Sources and environment

- OMNeT++: 6.4.0
- INET: 4.6.0 (`inet-4.6.0-2b58f3450a`)
- Official source: [INET 4.6 User's Guide](https://inet.omnetpp.org/docs/users-guide/),
  accessed 2026-09-19. Relevant sections: Using the INET Framework, Networks,
  Network Nodes, Network Autoconfiguration, and Collecting Results.

## Verification evidence

- Build: `opp_env run inet-4.6.0 -c 'cd .../omnetpp && make makefiles && make MODE=debug'`
  completed successfully on 2026-09-19. The generated source build had no
  local C++ objects and used the INET runtime library at execution.
- Cmdenv: `ThreeRouterEthernetBaseline` completed run 0 at the 660 s limit.
  INET resolved 1245 NED files. `r1.app[0]` recorded 10 sent packets (200 B),
  and `terminalHost.app[0]` recorded 10 received packets (200 B).
- Delay: `terminalHost.app[0].endToEndDelay` recorded 10 samples with a mean
  of 0.000031854 s, minimum 0.00001791 s, and maximum 0.00005277 s.
- Retention status: the completed Cmdenv output was overwritten by the
  time-limited Qtenv startup check before it could be preserved. The transient
  Qtenv output was removed because it was not a completed run. The tracked
  `.qtenvrc` file was restored unchanged. Re-run Cmdenv before relying on
  retained raw results; that re-run is pending approval.

## Pending validation

Qtenv startup was exercised successfully under WSLg: it initialized, resolved
the 1245 INET NED files, and loaded OMNeT++ and INET image resources. Visual
topology inspection remains pending because the temporary GUI startup check
did not include human inspection of the rendered model. In the WSLg environment, run
`opp_env shell omnetpp-latest`, then `omnetpp`; launch
`ThreeRouterEthernetBaseline` in Qtenv and inspect the four-node Ethernet
line and configurator. Acoustic behavior and energy validation are not
applicable because no acoustic component is enabled.
