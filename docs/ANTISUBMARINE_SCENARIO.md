# AntiSubmarine mobile reporting scenario

## Purpose and scope

This baseline measures delivery of periodic status reports from moving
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

The shared configuration defines sound propagation, spherical spreading,
Thorp absorption, correlated path-loss variation, and a fallback frequency for
medium range estimates. Fading state is reused while endpoints remain within
their configured position cells, then evolves with the configured temporal
correlation. This is a propagation-model approximation; application nodes do
not inspect peer positions. Scenario INIs define the radio channel, modulation,
header, noise, receiver thresholds, transmit power, and additional packet-error
probability.

The AntiSubmarine transmit power represents an acoustic source-level estimate
in the scalar radio model, not electrical modem input power. The equipment
profile is based on a commercial underwater modem reference. Manufacturer
specifications do not model transducer directionality or site-specific
conditions. See the [modem selection guide](https://www.teledynemarine.com/en-us/products/SiteAssets/Benthos/Modems%20Product%20Selection%20Guide_2025.pdf).

Receiver sensitivity is calibrated against the deterministic path-loss model
to place reception loss near the intended operating distance. It is not a hard
distance cutoff: path-loss variation and receiver packet errors can cause
failures before, or receptions near, that transition.

## Topology, coordinates, and movement

The network contains mobile acoustic nodes, a fixed underwater receiver, and a
terminal host. The receiver accepts acoustic reports and hands them to that host over a direct
`Eth100M` Ethernet link using UDP. Its radio is receive-only and has no acoustic
transmit connection. Mobile nodes use duplicate-suppressed acoustic flooding
and do not use other nodes' locations for forwarding decisions.

Node positions, depths, speeds, report profiles, and the circular mobility
boundary are defined in the scenario INI. Each mobile uses a seeded heading,
travels in straight segments, and reflects from the boundary. The custom
mobility advances to the exact line-circle intersection and rejects a start
position outside the configured boundary; it is based on INET
`MovingMobilityBase`. Forwarding has no fixed logical range cutoff. The
visualized range is a display reference; packet reception depends on PHY path
loss and radio thresholds.

In `AntiSubmarineBoatPresent`, the obstruction represents a submarine that
follows the shared one-week horizontal route while remaining at z = −50 m.
This uses the scenario's illustrative sea surface (z = 0 m) and seabed
(z = −100 m), so the submarine is halfway between them. The scenario-specific
trace preserves the route timing and x/y positions while setting every route
point's z coordinate to −50 m. It retains the shared four-band acoustic-noise
profile. The network instance uses INET's `misc/sensor2` icon; other scenarios
continue to use the shared target icon.

Version-matched references checked 2026-12-08:

- [INET 4.6.0 `MovingMobilityBase` API](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/base/MovingMobilityBase.h)
  and [implementation](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/mobility/base/MovingMobilityBase.cc).
- [INET transmission medium guide](https://inet.omnetpp.org/docs/users-guide/ch-transmission-medium.html).
- [OMNeT++ 6.4.0 User Manual](https://doc.omnetpp.org/omnetpp/manual/),
  including initialization and simulation-library semantics.
- [OMNeT++ 6.4 Tutorial, Part 3: NED parameter assignments and INI overrides](https://docs.omnetpp.org/6.4/tutorials/tictoc/part3),
  section “Assigning a Value”; checked while verifying effective scenario radio thresholds.

## Traffic and forwarding behavior

Each mobile generates periodic status reports, and selected mobiles also send
the configured faster report format. The initial reports have no detector
sample. When a report timer coincides with an alert boundary, it waits for the
detector's sample-aligned reading before creating the report. Later alert
deadlines continue on the detector's configured cadence, including when a
deadline falls between sample boundaries. Every report is broadcast
acoustically. A mobile that receives a new, error-free report schedules one
rebroadcast; duplicate state lets each node forward that report at most once.
The packet carries report identity and hop history, not node positions. The
receiver accepts each unique decoded report and hands it to the terminal host
over UDP and Ethernet.

Originators and forwarding nodes use unslotted ALOHA: each draws an
independent uniform delay from the configured access interval before
transmitting, without carrier sensing, slots, acknowledgments, or
retransmission after a lost copy.
The scenario's packet-error probability is independently applied at each
receiver, and PHY error-marked frames are discarded. Each node records report
identities and ignores repeats. Random backoff reduces simultaneous
transmissions, while per-node duplicate state prevents forwarding loops.
Forwarding does not use a global topology view or another node's position.
This location-free flood may use more transmissions than progress-based
forwarding.

### Status payload bytes and hop logging

AntiSubmarine status reports carry the AntiSubmarine-only
`AcousticNodeStatusDetection` `FieldsChunk`, with node ID, report time, latest
completed mean packetless-disturbance power, signal-present duration, and a
sample-availability flag. At detector-alert boundaries, these values come
from the detector window ending at the same simulation time. Power and
duration use the units declared by the payload fields. The serializer writes
the fields in one of the app's supported report formats and zero-pads the
remaining payload. Generated counters and packet names follow the selected
format. The radio header remains separate; transmit airtime is calculated from
the radio's configured bitrate, header length, and preamble duration. The
terminal derives a detection from its configured power and duration
thresholds. AntiSubmarine does not send separate detector alert/check packets.
The terminal host writes each accepted unique report to
`${resultdir}/terminal-messages.csv`. Rows include the decoded report identity,
send time, payload length and bytes, detector reading, sample-availability
flag, and `hop_history`. The history is carried as packet metadata; it records
the forwarding path and does not contribute to the modeled payload. Reports
lost before reaching the terminal do not appear in this CSV. Per-hop CSV and
`PACKET_HOP` application logging are not enabled.

## Reproducibility and measurements

The `[General]` configuration declares the stop condition, warm-up, RNG
mapping, and seeds. INET path-loss variation uses its assigned stream; heading,
packet-error, and ALOHA-backoff draws use OMNeT++'s default stream. Generated
report counts can be checked against the app signals and the configured run
duration.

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

Delivery ratio is derived by dividing unique terminal receptions by the total
generated reports. A report may be rebroadcast by multiple nodes, but each node
forwards a given report at most once.
No acceptance threshold has been specified. Results describe this seeded
baseline only and are not an estimate of real-world system reliability.

## Latest full-duration run

On 2026-12-09, `AntiSubmarineBoatPresent`, run 0, completed a seven-day
Cmdenv run with OMNeT++ 6.4.0 and INET 4.6.0. It used seeds 12345 and 12346
with no warm-up and delivered 15,712 reports to the terminal. The `.sca`,
`.vec`, `.vci`, terminal CSV, and console log are in
[`simulations/AntiSubmarine/results/one-week-cmdenv/`](../simulations/AntiSubmarine/results/one-week-cmdenv/).
This is one run and does not estimate run-to-run variability or validate
real-world delivery performance. The exact command and run ID are in
`AIUSE.md` under 2026-12-09. The full-duration boat-absent counterpart has not
been run on the current configuration.

## Detector readings

AntiSubmarine uses the `AcousticNodeStatusDetection` format, with 60 B and
180 B report payloads. Reports carry the latest completed passive-detector
sample when one is available. The terminal applies the configured power and
duration thresholds; AntiSubmarine does not send separate detector packets.
The full-duration boat-present result above is one seeded run, not physical
validation or an estimate of run-to-run variability.
