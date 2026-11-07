# AntiSubmarine mobile reporting scenario

## Purpose and scope

This baseline measures delivery of periodic status reports from seven moving
underwater acoustic nodes to a fixed surface collection point through a fixed
underwater relay. It is the first mobile-reporting slice of the anti-submarine
scenario. It does not model target detection, classification, or response.

The simulation network is `AntiSubmarineNetwork` and its baseline is
`AntiSubmarineMobileReporting` in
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

There are seven mobile nodes, one separate fixed relay at `(1700, 600, -100)` m,
and a fixed collection point at `(1700, 600, 0)` m. The relay forwards reports
over the same acoustic medium directly to the surface point. The maximum
logical link distance is 5 km in three dimensions.

Mobile starting positions reuse the HarbourProtection battery coordinates,
scaled so the farthest pair is 30 km apart and translated to center that pair
on the relay/collection-point x/y. All mobiles start at z = -100 m. The four
nodes farthest from the relay (n0, n1, n4, n5) move at 3 knots (1.54333 m/s)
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
seconds, beginning at time zero. Reports enter a FIFO queue. At each report
generation, the node retries the queue head if it previously had no route.
Mobile forwarding selects an in-range neighbor (at most 5 km away) that is
strictly closer to the relay, choosing the candidate closest to the relay. If
the relay itself is within range, it is the closest next hop. The relay sends
each received report directly to the collection point.

Medium access is pure ALOHA: each node transmits as soon as its local radio is
available, without carrier sensing, slots, acknowledgments, or retransmission
after a lost radio copy. Simultaneous starts are allowed by setting INET's
`sameTransmissionStartTimeCheck` to `ignore`. A receiver applies the configured
30% packet-error probability independently to each copy it receives; PHY
error-marked frames are also discarded. A frame delivered to a non-addressed
receiver is discarded. This is an initial routing and reporting model, not a
complete MAC or reliable transport protocol.

## Reproducibility and measurements

The baseline runs for 3 days with no warm-up, run number 0, two Mersenne
Twister RNG streams seeded with 12345 and 12346. INET path-loss variation uses
RNG stream 1; model heading and packet-error draws use OMNeT++'s default stream
0. The expected generated counts over the inclusive t=0 to t=259200 s interval
are 30,247 60-byte reports and 34,564 180-byte reports, 64,811 total.

Recorded metrics are:

- `status60PacketsGenerated` and `status180PacketsGenerated`: emitted reports,
  in packets, from each mobile app.
- `reportsReceivedAtRelay`: reports accepted by the relay, in packets.
- `reportsForwardedByRelay`: reports submitted to the relay radio, in packets.
- `collectorReportsReceived`: reports accepted at the surface collection
  point, in packets.
- `endToEndDelay`: generation-to-collection time for accepted reports, in
  seconds; the collection-point vector and mean are recorded.
- `receiverPerDrops` and `phyErrorDrops`: rejected receiver copies, in frames.
  These count copies at each receiver and are not unique end-to-end reports.
- `reportsStillQueuedAtStop`: reports still waiting in each mobile or relay
  FIFO at the stop time, in packets.

Delivery ratio is derived as `collectorReportsReceived / 64811`; the numerator
counts unique reports because each report has one selected next hop per stage.
No acceptance threshold has been specified. Results describe this seeded
baseline only and are not an estimate of real-world system reliability.

## Verification record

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
  generated counts (64,811 total), 2,812 relay receipts/forwards, and 1,189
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

OMNeT++ INI includes are resolved relative to the including INI file in the
installed 6.4.0 source (`src/envir/inifilereader.cc`, checked 2026-11-06).
INET 4.6.0's `RadioMedium.ned` defines `sameTransmissionStartTimeCheck` values
including `ignore`; see the [version-matched source](https://github.com/inet-framework/inet/blob/v4.6.0/src/inet/physicallayer/wireless/common/medium/RadioMedium.ned).
