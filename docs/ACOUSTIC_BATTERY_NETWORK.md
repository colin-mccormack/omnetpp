# HarbourProtection acoustic network

The current configuration is
[`simulations/HarbourProtection/omnetpp.ini`](../simulations/HarbourProtection/omnetpp.ini).
Run commands and Release/Debug executable paths are in
[Running the scenarios](RUNNING.md).

## Network and detection

Seven fixed batteries send reports through three acoustic routers to an
Ethernet-connected terminal. Batteries sample one-second windows and send a
38 B detector report every 30 seconds, including when the reading is negative.
A window is positive when packetless disturbance power reaches 10 nW and the
signal is present for at least 500 ms. Each report includes the battery's own
coordinates and received level; the model does not estimate source range,
position, or bearing. Battery status reports are 20 B and are sent every
1200 seconds while the battery is active.

The obstruction emits four noise bands centered at 500 Hz, 3 kHz, 10 kHz, and
25 kHz. The 10 kHz band overlaps the packet channel. The configured band
powers are illustrative assumptions, not a measured vessel spectrum. Passive
detection and packet reception use the same acoustic medium.

The battery radios use 10 kHz carrier and bandwidth, 5 kbps bitrate, and
200 ms TDMA slots. The configured receiver-side packet error rate applies
independently on acoustic hops; PHY errors can cause additional losses. The
explicit packet error rate does not apply to Ethernet.

## Propagation model

`AcousticPathLoss` combines spherical spreading and Thorp absorption with an
optional zero-mean Gaussian loss fluctuation. For three-dimensional distance
`r` in metres, the base loss is
`10 k log10(max(r, 1)) + alpha(f) r/1000` dB, where `k=2` and `alpha(f)` is
Thorp absorption at the signal's center frequency. The configured fluctuation
has a 3 dB standard deviation and a 1 second correlation time. These values
have no measurement provenance and are model assumptions.

The fluctuation follows an Ornstein–Uhlenbeck process. Each unordered endpoint
pair and carrier frequency has a state; reverse directions share it. The INI
rounds endpoint coordinates into 2 m cells, so nearby positions may share the
same state. This approximation does not model multipath, Doppler,
frequency-selective fading, or acoustic waveforms. The current INI disables
radio range filtering, so the deterministic inverse range calculation does
not cull receptions.

The passive detector uses the same mobility coordinates as the radio medium.
The example sea surface is z=0 m, batteries and gateways are at z=−100 m, and
the source is at z=−5 m. These are illustrative coordinates, not site
measurements. The modeled source level and power conversions are assumptions,
not calibrated equipment characteristics.

## Routing and display

`routeMap` is a fixed routing table: each battery follows its configured next
hop. It does not calculate or optimize routes. IDs `a`–`g` correspond to
`battery[0]`–`battery[6]`; gateways use IDs `r1`–`r3`, and the terminal is
`terminalHost`.

Physical x/y/z coordinates determine mobility and propagation. Qtenv projects
x/y onto a fixed 2D isometric view, and labels show node state, routing or
forwarding counts, queue depth, and depth. There are no per-node sensing or
communication-range circles. Direct visual inspection of the current Qtenv
layout is pending.

The passive detector and current full-duration run are documented in
[Shared boat detection](SHARED_BOAT_DETECTION.md) and
[its verification record](BOAT_DETECTION_VERIFICATION.md).
