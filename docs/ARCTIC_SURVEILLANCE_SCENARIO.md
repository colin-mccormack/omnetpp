# ArcticSurveillance

## Objective

The scenario configuration describes three acoustic sources at increasing
distances from one receiver and an Ethernet-connected terminal. It records
delivery and delay as a function of the configured source bitrate and distance.
This is a description of the current model configuration; acceptance criteria
and a validated physical interpretation have not been specified here.

## Environment and execution

The project baseline is OMNeT++ 6.4.0 with INET 4.6.0. The network and default
configuration are declared in
[`simulations/ArcticSurveillance/omnetpp.ini`](../simulations/ArcticSurveillance/omnetpp.ini).
Shared RNG settings are declared in
[`simulations/omnetpp.ini`](../simulations/omnetpp.ini): two RNG streams with
Mersenne Twister seeds 12345 and 12346. `[General]` retains scalars, disables
vectors, and sets a 30-day stop time. The boat-present and boat-absent
configurations extend the radio profile and run for 7 days. Warm-up is 0 s. No
multi-run repetition count is configured; the documented runs use run 0.

## Topology and behavior

The network contains three battery source nodes, three channel-specific radios
at one acoustic receiver, an Ethernet terminal, and an IPv4 configurator. The
receiver is at (0, 0, -100 m). To show the requested ordering on a physical map
scale, the sources are configured at x = -10, -30, and -100 km for n0, n1, and
n2 respectively; all have y = 0 m and z = -100 m. Their rates and radio
profiles are:

| FDMA channel | Source | Distance | Bitrate | Center frequency | Bandwidth | Occupied band |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 0 | n0 | 10 km | 100 bps | 25 kHz | 3 kHz | 23.5–26.5 kHz |
| 1 | n1 | 30 km | 10 bps | 3 kHz | 500 Hz | 2.75–3.25 kHz |
| 2 | n2 | 100 km | 100 bps | 500 Hz | 100 Hz | 450–550 Hz |

Arctic uses fixed FDMA channel assignments: each source stays on its own
non-overlapping center-frequency/bandwidth pair, and gateway radio 0, 1, or 2
listens on the corresponding source channel. `radioMedium.listeningFilter =
true` enforces that a radio receives only signals with a compatible channel
profile. The shared medium can therefore handle transmissions that overlap in
time on different channels. This is fixed channelization, not a dynamic
channel allocator or a TDMA schedule. The scalar PHY models ideal channel
separation; it does not model adjacent-channel leakage or real modem filters.

The boat-present configuration enables the shared scheduled obstruction. Its
one-week trace is inherited from `simulations/omnetpp.ini`: the boat follows
the x-axis between 0 and 6.5 km at y = 0 m and z = -5 m. The acoustic
receiver is at (0, 0, -100 m), so every trace point remains within about
6.501 km of it. With the revised negative-x source positions, the boat's
horizontal distance ranges are 10–16.5 km from n0, 30–36.5 km from n1, and
100–106.5 km from n2. The boat-absent configuration disables the obstruction.

Report intervals are 1, 2, and 3 hours. The current INI stops all three
sources at 7 days; `[General]` has a 30-day simulation limit, but the sources
do not generate reports for the remaining time.
All radios retain BPSK. Arctic uses an Arctic-only bandwidth-scaled scalar
background-noise model. It treats the shared -61.87 dBm over 10 kHz as a
flat noise-density reference and scales integrated noise power linearly with
each radio's listening bandwidth.
The passive detector applies the same bandwidth scaling to its reported
background disturbance baseline: P_band = P_reference × B_listening /
B_reference. With the current 10 kHz reference, the detector baselines are
−67.10 dBm at 3 kHz, −74.88 dBm at 500 Hz, and −81.87 dBm at 100 Hz. These
are steady background floors; the reading changes within a band only when
packetless acoustic disturbance is received. This is an explicit
approximation, not a measured ocean-noise spectrum. The receiver
uses one radio per channel, all connected to its existing gateway app.
The existing receiver sensitivity parameters are unchanged; under this shared
noise reference they sit about 21 dB above the corresponding noise floors,
not the former 4 dB margin.
The named `ArcticSurveillanceRadioProfile`, inherited by the boat-present,
boat-absent, and receiver-ramp variants, sets `pathLoss.spreadingFactor = 1`
and applies a 10 dB standard deviation of correlated path-loss variation only
to channels at or below 1 kHz, with a 1800 s correlation time. This explicit
low-frequency fading assumption gives n2 both decoded and PHY-corrupted
reports in the sampled boat-present run while leaving the 25 kHz n0
propagation profile usable. It is not a measured Arctic channel. Higher-
frequency channels retain the shared 3 dB, 1 s variation. The `[General]`
configuration uses the shared factor 2 and variation settings. AntiSubmarine
and HarbourProtection also retain the shared settings.

The revised 100 km n2 placement is a display-friendly rough estimate, not a
validated long-range link distance. The low-frequency radio profile remains a
scalar model assumption. Mosca et al. report a
450-550 Hz source, source level above 200 dB re 1 μPa at 1 m with 1 kW
excitation, and 100 bit/s communication at 1000 km. The project's scalar
transmitter power is not calibrated to that acoustic source level, and its
BPSK model does not include the specialized modem's coherent multipath
processing. This configuration must not be presented as a reproduction of
that modem.

Each source also has a passive detector that uses received packetless
disturbance power and signal duration. The detector does not read the
obstruction's position or route. The receiver has a shared packet error rate
of 0.3; source n1 has a configured linear receiver PER ramp from 0.3 at 0 s to
0.5 at 7 d. The 10% to 80% example changes only the acoustic receiver's PER
ramp and sets the n1-specific ramp to zero.

### Long-range profile sources

- Mosca, Matte, and Shimura, “Low-frequency source for very long-range underwater communication,” *Journal of the Acoustical Society of America*, 133(1), EL61-67 (2013), DOI [10.1121/1.4773199](https://doi.org/10.1121/1.4773199). The [PubMed record](https://pubmed.ncbi.nlm.nih.gov/23298019/) was accessed 2026-11-29; relevant abstract details are the 450-550 Hz operating band, source level above 200 dB re 1 μPa at 1 m with 1 kW excitation, and 100 bit/s at 1000 km.
- Freitag and Stojanovic, “Basin-Scale Acoustic Communication: A Feasibility Study Using Tomography M-sequences,” OCEANS 2001. [WHOI/MIT copy](https://www.mit.edu/~millitsa/resources/pdfs/basin.pdf), accessed 2026-11-29; relevant abstract and Sections I-III describe a 3250 km ATOC signal at 75 Hz, effective low-rate direct-sequence signaling, and specialized adaptive equalization / coherent processing.
- INET 4.6.0 installed source, `IsotropicScalarBackgroundNoise::computeNoise()` and `ScalarNoise`: the stock scalar noise implementation requires the configured noise bandwidth to equal the listening bandwidth. Arctic therefore uses a narrow subclass that scales the reference power per listening bandwidth. AntiSubmarine and HarbourProtection retain the stock shared model.

These values describe configured parameters. Network construction and
delivery behavior are reported in the verification record below.

## Metrics

The source app declares generated-report counts. Every Arctic JANUS user-data
field now contains an 8-bit numeric node ID and 26 bits of quantized sensor
data: signed disturbance power in 0.1 dBm units plus signal-present duration in
milliseconds. Node codes 0–6 map to n0–n6. Power uses signed 11-bit two's
complement in the high bits, covering -102.4 to +102.3 dBm in 0.1 dB steps.
Duration occupies the low 15 bits and ranges from 0 to 32.767 s. Values outside
either range are saturated when encoded. The otherwise-unused combination
(-102.4 dBm, 32.767 s) marks “no sample.” The data keeps the JANUS user field
at 34 bits and the complete model chunk at 64 bits.

The source attaches the latest completed passive-detector reading to periodic
reports and sends a sensor report when a new detector window is delivered. The
terminal decodes the reading and makes its own decision using the configured
power and minimum-duration thresholds; the source's local boolean decision is
not transmitted. The receiver independently applies the same rule for its
gateway counters. The terminal counts unique reports, valid sensor reports,
positive detections, and emits generation-to-terminal delay samples in
seconds. Metric declarations are in the Arctic acoustic app and terminal NED
files under `src/arcticsurveillance/`.

The `phyErrorDrops` counter increments only when a packet reaches the acoustic
app with INET's bit-error flag set. A frame rejected before the scalar receiver
produces an upper-layer packet is not included, so this counter is not a total
radio-loss counter. The gateway PER drop count is a separate, application-level
loss mechanism. In the installed INET 4.6.0 source, `ApskReceiver` uses
`ApskErrorModel` by default; `FlatReceiverBase` computes its error probability
from SNIR, and the receiver marks unsuccessful packets with a bit-error flag.
These semantics explain why an application PER can be nonzero while this PHY
counter remains zero.

## Configuration variants

The INI defines boat-absent and boat-present one-week configurations and a
receiver PER ramp example. Shared seeds are 12345 and 12346; the current
documented invocation uses run 0. The radio profile and fixed FDMA channel
assignments are defined in the shared Arctic scenario config and apply to
each named configuration.

## Latest full-duration run

On 2026-12-09, `ArcticSurveillanceBoatPresent`, run 0, completed a seven-day
Cmdenv run with seeds 12345 and 12346 and no warm-up. The terminal accepted
41,357 reports. The clean reproduction, including scalar/vector output and
terminal CSV, is in
[`simulations/ArcticSurveillance/results/one-week-cmdenv/clean-reproduction-20261209/`](../simulations/ArcticSurveillance/results/one-week-cmdenv/clean-reproduction-20261209/).
This is one configured run; it does not estimate run-to-run variation or
validate the assumed radio profile against field measurements. The full run
record is in `AIUSE.md` under 2026-12-09.
