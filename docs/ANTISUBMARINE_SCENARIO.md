# AntiSubmarine mobile reporting scenario

## Purpose and scope

This baseline measures delivery of periodic status reports from seven moving
underwater acoustic nodes to a fixed terminal host through a fixed underwater
receiver and an Ethernet link. The nodes also report local passive acoustic
disturbance measurements; these support a threshold-based detection decision,
not target classification, localization, or response.

The simulation network is `AntiSubmarineNetwork`; its current baseline is the
`[General]` configuration in
[`simulations/AntiSubmarine/omnetpp.ini`](../simulations/AntiSubmarine/omnetpp.ini).
Both this scenario and HarbourProtection include
[`simulations/omnetpp.ini`](../simulations/omnetpp.ini), which holds the shared
acoustic propagation, noise, channel, and receiver defaults. Scenario INIs
override only scenario-specific settings, including packet-error probability.

## Shared acoustic medium and radio profile

The shared configuration uses a 1,500 m/s sound speed, spherical spreading
(factor 2), Thorp absorption, 3 dB correlated path-loss variation with a 1 s
correlation time, and a 500 Hz fallback frequency for medium range estimates.
Radio transmissions use a 10 kHz center frequency and 10 kHz bandwidth, BPSK,
an 8-bit radio header, no preamble, -57.87 dBm receiver sensitivity and energy
detection threshold, and a 4 dB SNIR threshold. Background noise is -61.87 dBm
over 10 kHz. The HarbourProtection profile retains a 50% additional
per-receiver packet-error probability; AntiSubmarine sets it to 30%.

The AntiSubmarine transmit power is 26.5 W in the scalar radio model. This is
the isotropic free-field acoustic-power equivalent of a 185 dB re 1 µPa at 1 m
source level (using 1,500 m/s sound speed and nominal seawater density), not a
claim about electrical modem input power. The equipment reference is the
Teledyne Benthos ATM LF profile: 9–14 kHz, data rates including 1 kbps, and
advertised typical range up to 6 km. Those are manufacturer specifications;
the scalar model does not represent transducer directionality or site-specific
conditions. See the [2025 modem selection guide](https://www.teledynemarine.com/en-us/products/SiteAssets/Benthos/Modems%20Product%20Selection%20Guide_2025.pdf),
accessed 2026-11-06.

## Topology, coordinates, and movement

There are seven mobile nodes, one fixed acoustic receiver at `(1700, 600, -100)` m, and a
terminal host at `(1700, 600, 0)` m. The receiver accepts acoustic reports and hands them to that host over a direct
`Eth100M` Ethernet link using UDP. Its radio is receive-only and has no acoustic
transmit connection. Mobile nodes retain the existing opportunistic acoustic
forwarding behavior. The maximum logical
acoustic link distance is 5 km in three dimensions.

Mobile starting positions reuse the HarbourProtection battery coordinates,
scaled so the farthest pair is 30 km apart and translated to center that pair
on the receiver/collection-point x/y. All mobiles start at z = -100 m. The four
nodes farthest from the receiver (display labels a, b, e, f) move at 3 knots (1.54333 m/s)
and also produce the larger report. The remaining three move at 0.5 knots
(0.257222 m/s). Each mobile receives a seeded uniform initial heading, travels
in straight segments, and reflects its velocity at the 15 km circular boundary
centered on the collection-point x/y. The custom mobility advances the exact
line-circle intersection between 1-second updates; it is based on INET 4.6.0
`MovingMobilityBase`.

Version-matched references checked 2026-11-06:

- [INET 4.6.0 `MovingMobilityBase` API](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/base/MovingMobilityBase.h)
  and [implementation](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/base/MovingMobilityBase.cc).
- [INET transmission medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html).
- [OMNeT++ 6.4.0 User Manual](https://doc.omnetpp.org/omnetpp/manual/),
  including initialization and simulation-library semantics.

## Traffic and forwarding behavior

Each mobile generates a 60-byte status report every 60 seconds, beginning at
time zero. The four faster mobiles also generate a 180-byte report every 30
seconds, beginning at time zero. Every report is broadcast acoustically. A
mobile forwards a successfully decoded report only when its own current
three-dimensional distance to the receiver is strictly less than the sender
position carried in that transmission. A node does not inspect other mobile
positions. The receiver accepts each unique decoded report and hands it to the
terminal host over UDP and Ethernet.

Originators and eligible forwarders use unslotted ALOHA: each draws an
independent uniform delay from 0 to 5 seconds before transmitting, without
carrier sensing, slots, acknowledgments, or retransmission after a lost copy.
The configured 30% packet-error probability is independently applied at each
receiver, and PHY error-marked frames are discarded. Each node records report
identities and ignores repeats. While waiting to forward, it cancels its
pending copy if it overhears that report from a sender at least as close to
the receiver as itself. This suppression uses overheard broadcasts only; mobile
nodes do not communicate directly. Random backoff and suppression reduce
duplicate transmissions but cannot prevent all collisions or duplicates.
Strict distance progress and per-node duplicate state prevent forwarding
loops.

### Status payload bytes and hop logging

AntiSubmarine status reports carry the AntiSubmarine-only
`AcousticNodeStatusDetection` `FieldsChunk`, with node ID, report time, latest
completed mean packetless-disturbance power, and signal-present duration. A
sample-available flag distinguishes the initial report from one with a detector
sample. Power is encoded in 0.1 dBm units and duration in milliseconds. The
modeled chunk length remains 60 B or 180 B; the separate radio header is 1 B.
The fields occupy 19 bytes and the remaining payload is zero padding. The
terminal derives a detection when reported power meets its configured threshold
and signal-present duration meets the configured minimum. Standalone 64 B
detector alert/check packets are not sent by AntiSubmarine. Human-readable logs
use display labels a–g for n0–n6 in node-ID fields, packet names, and mobile-node
paths. This presentation mapping is shared with HarbourProtection through
`src/common/format/NodeLabels.h`; the CSV `payload_hex` column still contains
the original payload bytes, excluding the radio header.

Each app-level broadcast and each packet copy delivered to an app is recorded
as a CSV row, including copies later rejected for a PHY/PER error. A send row
is written immediately before the app submits the frame to its radio; a
receive row is written when the app receives the radio's frame copy. A report
lost before any app receives it has a send row but no receive row. The same
event and payload are printed with OMNeT++ `EV_INFO` as
`PACKET_HOP`.

The output is `${resultdir}/${configname}-${runnumber}-packet-hops.csv`.
Accepted reports at the terminal host are also written to
`${resultdir}/terminal-messages.csv` with their decoded ID, sequence, send time,
payload length, complete payload hex, and `hop_history`. The history is a
semicolon-separated list of `node|received_time_s|sent_time_s` records. Mobile
receive time is when that node accepts a useful, error-free copy for forwarding;
the receiver receive time is when it accepts the report, and the receiver send time
is when IPv4 hands its UDP packet to Ethernet. The final receiver is not added
as a forwarding hop. The diagnostic history is stored as packet metadata and
does not contribute to the 60 B/180 B modeled payload. Terminal CSV rows record
the derived detection count, disturbance power, signal-present duration, and
sample-availability flag.
packet-hop CSV columns
are event time in seconds, event, node, from/to node labels, source ID,
sequence, payload length in bytes, decoded payload ID, send time in
nanoseconds, and full payload hex. Mobile-node labels in these columns use
a–g; receiver and broadcast labels retain their existing names. In Qtenv,
inspect the **Log** view; in Cmdenv, inspect the terminal output or the log
file captured by the launch command. The dated verification commands below use the earlier
`AntiSubmarineMobileReporting` name and historical output paths. For a current
run, use the selected configuration and result directory:

```sh
head -5 simulations/Results/AntiSubmarine/General-Run0/General-0-packet-hops.csv
```

The payload hex begins with the original two-byte ASCII node ID and the 8-byte
big-endian nanosecond timestamp. For example, display label `a` corresponds to
wire ID `n0`, which at time zero starts
`6e300000000000000000`; the remainder is zero padding. Use the CSV's
`payload_sent_at_ns` integer column when importing into spreadsheets, which
may round large integers represented as hex.

## Reproducibility and measurements

The baseline runs for 3 days with no warm-up, run number 0, two Mersenne
Twister RNG streams seeded with 12345 and 12346. INET path-loss variation uses
RNG stream 1; model heading, packet-error, and ALOHA-backoff draws use
OMNeT++'s default stream 0. The expected generated counts over the inclusive t=0 to t=259200 s interval
are 30,247 60-byte reports and 34,564 180-byte reports, 64,811 total.

Recorded metrics are:

- `status60PacketsGenerated` and `status180PacketsGenerated`: emitted reports,
  in packets, from each mobile app.
- `reportsReceivedAtReceiver`: reports accepted by the receiver, in packets.
- `reportsForwardedByReceiver`: unique reports handed from receiver to terminal via
  UDP, in packets.
- `collectorReportsReceived`: unique reports accepted by the Ethernet terminal
  host, in packets.
- `endToEndDelay`: generation-to-terminal time for accepted reports, in
  seconds; the terminal vector and mean are recorded.
- `receiverPerDrops` and `phyErrorDrops`: rejected receiver copies, in frames.
  These count copies at each receiver and are not unique end-to-end reports.
- `reportsStillQueuedAtStop`: reports still waiting in a FIFO or ALOHA backoff
  at the stop time, in packets.

Delivery ratio is derived as `collectorReportsReceived / 64811`; the numerator
counts unique reports because each report has one selected next hop per stage.
No acceptance threshold has been specified. Results describe this seeded
baseline only and are not an estimate of real-world system reliability.

## Historical verification record

The dated runs in this section used earlier versions of the INI configuration
and source tree. Their configuration names and result paths are retained as
provenance; use the current `[General]` baseline and named variants for new
runs.

- Environment: OMNeT++ 6.4.0, build `260506-2cf25223fe`; INET 4.6.0; WSL;
  Cmdenv and Qtenv startup exercised. A debug build using `libINET_dbg` passed.
- Build command:
  `opp_env run inet-4.6.0 -c 'cd src && make MODE=debug TARGET_DIR=/tmp TARGET_NAME=omnetpp_antisubmarine_dbg2 LIBS="-L../../inet-4.6.0/src -lINET_dbg" -j2'`.
- Full-run command (from the repository root):
  `opp_env run inet-4.6.0 -c 'cd simulations && LD_LIBRARY_PATH=/home/opp_env/default_workspace/workspace/inet-4.6.0/src:$LD_LIBRARY_PATH ../out/clang-debug/src/omnetpp_antisubmarine_dbg2 -u Cmdenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineMobileReporting -r 0 --result-dir=/tmp/antisubmarine-simple-final'`.
- Cmdenv smoke: `AntiSubmarineMobileReporting`, run 0, seed streams 12345 and
  12346, stop override 120 s; model initialized and completed.
- Full baseline: `AntiSubmarineMobileReporting`, run 0, seeds 12345/12346,
  warm-up 0, configured 259,200 s. It completed 3,574,403 events in 201.0 s
  wall time and peaked at approximately 1.26 GiB RSS. It recorded the expected
  generated counts (64,811 total), 2,812 receiver receipts/forwards, and 1,189
  collection-point receipts (1.83% delivery ratio). Mean delay among delivered
  reports was 178.73 s. Mobile queues held 1,682 reports at stop. This low
  delivery ratio and queueing are visible baseline outcomes requiring protocol
  or link-budget investigation before interpreting the scenario as useful
  operational coverage.
- Shared-medium smoke: `HarbourClear`, run 0, 30 s stop override; it loaded the
  top-level shared INI and completed.
- Qtenv: the `AntiSubmarineMobileReporting` model and image assets loaded. The
  process was stopped after 20 seconds; visual positions and interactive GUI
  behavior were not inspected. The forced timeout returned status 124 and
  printed undisposed-message warnings because Qtenv was stopped before normal
  shutdown. Startup command using the standard project executable:
  `opp_env run inet-4.6.0 -c 'cd simulations && timeout 20s ../src/omnetpp -u Qtenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineMobileReporting -r 0 --result-dir=/tmp/antisubmarine-user-qtenv'`.
- Raw files and logs are under `/tmp/antisubmarine-simple-final`,
  `/tmp/antisubmarine-simple-smoke2`, `/tmp/antisubmarine-user-qtenv`, and
  `/tmp/harbour-shared-medium-smoke`. They are not committed.
- The first rebuilt temporary executable linked release `libINET.so` and
  aborted in OMNeT++ unit-conversion initialization. Relinking against the
  installed `libINET_dbg.so` resolved startup; only the debug-linked executable
  was used for the verification runs listed above.

### Payload-logging verification addendum (2026-11-09)

Build used OMNeT++ 6.4.0 and INET 4.6.0:
`opp_env run inet-4.6.0 -c 'cd src && make MODE=debug TARGET_DIR=/tmp TARGET_NAME=omnetpp_antisubmarine_logging2 LIBS="-L../../inet-4.6.0/src -lINET_dbg" -j2'`.
Cmdenv ran `AntiSubmarineMobileReporting`, run 0, seed streams 12345/12346,
with a 120 s stop override and output in
`/tmp/antisubmarine-packet-log-final`. The run completed at t=120 s after
1,243 events. Its packet-hop CSV contains 73 rows (19 sends, 54 received
copies); the terminal CSV contains 2 accepted reports, matching
`collectorReportsReceived = 2` in the `.sca`. A payload check decoded every
hex value and confirmed its byte count, two-byte ASCII ID, signed big-endian
nanosecond timestamp, and zero padding (75 rows checked, zero mismatches).
The Cmdenv log contains both `PACKET_HOP` and `TERMINAL_MESSAGE` entries.

Cmdenv used `cmdenv-express-mode = false` and `**.cmdenv-log-level = info`;
express mode suppresses the module `EV_INFO` payload lines. A verbose run with
the default trace log level hit an existing simtime range error in INET radio
processing at t=0; the configured info-level run completed. Qtenv and Docker
were not exercised for this change. Docker is not installed in this
environment. Follow the run steps in `docs/RUNNING.md`; rebuild the container
after source changes before expecting the CSV/log output there.

Version-matched references checked 2026-11-09: OMNeT++ 6.4.0 [TicToc
logging tutorial](https://docs.omnetpp.org/6.4/tutorials/tictoc/part3) for
`EV_INFO` and runtime log display; INET 4.6.0 [Developer's Guide: Working with
Packets](https://inet.omnetpp.org/docs/developers-guide/ch-packets.html) for
typed packet chunks and modeled chunk lengths.

### Typed status payload refactor verification (2026-11-16)

`AcousticNodeStatus.msg` is shared under `src/common/packets`. AntiSubmarine
now creates and forwards that typed chunk; its CSV log adapter reconstructs
the established byte representation without changing CSV columns. Harbour-
Protection continues to use the same typed chunk and its existing 20 B length.

Build used OMNeT++ 6.4.0 and INET 4.6.0. The deterministic comparison used
`AntiSubmarineMobileReporting`, seed set 12345/12346, run 0, through 600 s to
exercise both 60 B and 180 B reports. The baseline and candidate
`packet-hops.csv` and `terminal-messages.csv` files matched byte-for-byte.
The 473 packet-hop records included 262 60 B rows and 211 180 B rows; their
IDs, timestamps, hop events, and payload hex matched. Scalar records also
matched. The `HarbourFerry90MinuteDemo`, run 0, completed to its 5400 s stop
time with both binaries; its terminal CSV matched byte-for-byte and all scalar
records matched. These comparisons cover the configured deterministic samples
and do not establish behavior for every run or stochastic seed. Qtenv was not
used because this change does not alter topology or GUI behavior.

The source build command was:

```sh
opp_env run inet-4.6.0 -c "cd src && opp_makemake -f --deep -KINET_4_6_0_PROJ=../../inet-4.6.0 -DINET_IMPORT -I../../inet-4.6.0/src -L../../inet-4.6.0/src -lINET_dbg && make MODE=debug -j2"
```

Both run comparisons used Cmdenv, `-n .:../src:../../inet-4.6.0/src`, `-r 0`,
and the config names above; AntiSubmarine also used `--sim-time-limit=600s`.
The baseline executable was
`/tmp/omnetpp-common-format-check2`; the rebuilt candidate was
`/tmp/omnetpp-typed-status-candidate`. The AntiSubmarine logs and result files
were written under `/tmp/antisub-typed-{baseline,candidate}-short`, and the
HarbourProtection files under `/tmp/harbour-typed-{baseline,candidate}`.

### Broadcast forwarding and Ethernet terminal verification (2026-11-16)

AntiSubmarine reports now broadcast to all acoustic receivers. Each successfully
decoding mobile compares its own and the receiver's positions with the sender
position in the frame. A uniform 0–5 s unslotted ALOHA delay is used by report
originators and eligible forwarders. Hearing an equal-or-closer copy cancels a
pending forward, and per-node report history prevents repeat forwarding. The
receiver rechecks progress when its backoff expires so movement during the
delay cannot reverse the hop. The 5 s window was confirmed by the user. Report
sizes, report-generation intervals, node IDs, timestamps, and CSV columns
remain unchanged. The fixed receiver sends each accepted report over UDP and the
direct Ethernet link to the terminal host.

Build and runs used OMNeT++ 6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0
under WSL. `make MODE=debug -j2` completed after rebuilding
`src/antisubmarine/acoustic/AntiSubmarineApp.cc`. Cmdenv ran
`AntiSubmarineMobileReporting`, run 0, seeds 12345/12346, no warm-up, with a
120 s stop override. The exact run command was:

```sh
opp_env run inet-4.6.0 -c 'cd simulations && ../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f AntiSubmarine/omnetpp.ini -c AntiSubmarineMobileReporting -r 0 --sim-time-limit=120s --result-dir=/tmp/antisubmarine-aloha-final'
```

The run generated 21 60 B and 20 180 B reports, recorded 48 acoustic sends
and 142 receiver copies, and delivered 6 unique reports to the terminal (3 of
each size). The terminal CSV and `.sca` both report 6 accepted reports. CSV
checks found no repeated send of a report by the same node, all sends had
destination `broadcast`, and all terminal report identities were unique. This
is a deterministic smoke run, not a full three-day delivery estimate.

`HarbourClear`, run 0, also initialized and completed a 0 s Cmdenv smoke run
with the same OMNeT++/INET versions; output is in
`/tmp/antisubmarine-harbour-smoke`. Qtenv loaded the AntiSubmarine NED model
and image assets. Its 20 s launch check was stopped by `timeout` before normal
shutdown; visual placement was not inspected, and the forced stop reported
undisposed-message warnings. Qtenv should be opened using the steps in
`docs/RUNNING.md` to inspect the acoustic receiver and Ethernet terminal layout.

Version-matched source references checked 2026-11-16: OMNeT++ 6.4.0
[Simulation Manual](https://doc.omnetpp.org/omnetpp/manual/); INET 4.6.0
[`Router.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/node/inet/Router.ned),
[`StandardHost.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/node/inet/StandardHost.ned),
[`Eth100M.ned`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/node/ethernet/Eth100M.ned),
and [`UdpSink`](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/applications/udpapp/UdpSink.cc)
for the router, terminal-host, Ethernet, and UDP receive components.

OMNeT++ INI includes are resolved relative to the including INI file in the
installed 6.4.0 source (`src/envir/inifilereader.cc`, checked 2026-11-06).
INET 4.6.0's `RadioMedium.ned` defines `sameTransmissionStartTimeCheck` values
including `ignore`; see the [version-matched source](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/medium/RadioMedium.ned).

## Status-carried detector readings

AntiSubmarine uses the separate `AcousticNodeStatusDetection` message format;
HarbourProtection continues to use `AcousticNodeStatus`. The 60 B and 180 B
AntiSubmarine payload lengths are unchanged. At 120 s, run 0, with 0 s warm-up
and shared seeds 12345/12346, the boat-present smoke run delivered 6 status
reports to the terminal (3 of each size), of which 4 carried detector samples
and 1 derived positive. The boat-absent run delivered 6 status reports (3 of
each size), of which 4 carried samples and none were positive. No standalone
64 B detector packets appeared in the packet-hop log. These are short model
checks, not physical validation or full-duration experiment results.

The debug build passed with OMNeT++ 6.4.0 and INET 4.6.0. ArcticSurveillance
boat-absent and HarbourProtection boat-absent 120 s smoke runs also completed.
Qtenv was not exercised for this change.


### Receiver-role and source-specific PER verification (2026-11-30)

The fixed AntiSubmarine endpoint is now `AntiSubmarineReceiver` with role
`receiver`; it extends `StandardHost`, receives acoustic frames, and forwards
accepted reports over UDP/Ethernet. Its acoustic app output is left unconnected
and its radio starts in receiver mode. Mobile apps retain role `mobile` and
continue forwarding eligible reports. Both ArcticSurveillance and AntiSubmarine
use the same fixed endpoint role value, `receiver`.

Arctic receiver PER resolution uses the shared medium PER as its fallback, then
an optional receiver-wide ramp, then an optional source-local ramp configured
on that source node. The source ramp is keyed by `nodeId`; there is no special
case for `n1`. The baseline config places the existing 0.3-to-0.5, 0-to-7-day
ramp on `battery[1]`. The receiver-wide ramp config disables source-local ramps
so its 0.1-to-0.8 profile applies to all sources.

A forced debug build and three 1-second Cmdenv startup checks used OMNeT++
6.4.0 (build `260506-2cf25223fe`) and INET 4.6.0. The build command was
`opp_env run inet-4.6.0 -c "make -B -C src MODE=debug -j2"`. Runs used run 0
and a 1-second stop override for `General` in
`ArcticSurveillance/omnetpp.ini`, `ArcticSurveillanceReceiverPerRamp`, and
`General` in `AntiSubmarine/omnetpp.ini`. All three initialized and reached
the stop time. Arctic logs showed the source-local n1 ramp endpoints (0.3 at
0 s and 0.5 at 604800 s) and the receiver-wide ramp endpoints (0.1 at 100 s
and 0.8 at 500 s). AntiSubmarine initialized the renamed receiver. Logs and
results are under `/tmp/arctic-consistency-smoke`,
`/tmp/arctic-ramp-smoke`, and `/tmp/antisubmarine-receiver-smoke`. Qtenv,
full-duration runs, and packet delivery/metric counts were not checked in this
smoke.
