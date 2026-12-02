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
Mersenne Twister seeds 12345 and 12346. The configuration currently retains
scalars and disables vectors. Its warm-up is 0 s and its stop time is 30 d. No
multi-run repetition count has been specified; run 0 is the current documented
invocation.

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

Report intervals are 1, 2, and 3 hours; each source stops generating at 30 d.
All radios retain BPSK. Arctic uses an Arctic-only bandwidth-scaled scalar
background-noise model. It treats the existing -61.87 dBm over 200 Hz as a
flat noise-density reference, scales integrated noise power linearly with
listening bandwidth, and preserves a 4 dB receiver threshold margin. This is
an explicit approximation, not a measured ocean-noise spectrum. The receiver
uses one radio per channel, all connected to its existing gateway app.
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

## Verification record

> The verification entries below describe earlier source positions (10, 100,
> and 1000 km on positive x). They are historical evidence and do not validate
> the revised -10, -30, and -100 km geometry or its detection outcomes.

### Physical-scale map and revised source coordinates (2026-12-02)

The sources now use n0=(-10 km, 0 m, -100 m), n1=(-30 km, 0 m, -100 m), and
n2=(-100 km, 0 m, -100 m); the receiver remains at the origin horizontally.
The terminal retains its existing stationary position (1.7 km, 0.6 km, 0 m).
The Arctic position visualizer projects each module's mobility coordinate
through INET `CanvasProjection`; the 0.015 view scale is 15 px/km, with a
1700 px horizontal translation. The negative x positions produce the requested
left-to-right order while the ferry route remains unchanged. They also move
the sources to the opposite side of the receiver from the ferry route, so
radio and passive-detection outcomes change. The distances are rough display
and scenario estimates, not measured deployment locations.

OMNeT++ 6.4.0 / INET 4.6.0 debug build passed. Boat-present and boat-absent
Cmdenv run 0 samples each completed 3600 s with 0 s warm-up and RNG seeds
12345 and 12346. Commands, run from `simulations`, were:

```sh
../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f ArcticSurveillance/omnetpp.ini -c ArcticSurveillanceBoatPresent -r 0 --sim-time-limit=3600s --result-dir=/tmp/arctic-coords-present
../out/clang-debug/src/omnetpp_dbg -u Cmdenv -n .:../src:../../inet-4.6.0/src -f ArcticSurveillance/omnetpp.ini -c ArcticSurveillanceBoatAbsent -r 0 --sim-time-limit=3600s --result-dir=/tmp/arctic-coords-absent
```

The `.sca` mobility parameters confirm all three source xyz values. The
terminal CSV contained 174 present-case rows (n0=52, n1=73, n2=49) and 188
absent-case rows (n0=59, n1=67, n2=62), matching the terminal report counters.
Both samples recorded zero positive detections; these are one-run diagnostics,
not acceptance evidence or full-duration results. Qtenv loaded the network and
assets without model initialization errors and was stopped after 15 s. Direct
visual inspection of the rendered icon order remains pending.

### 34-bit JANUS sensor payload and terminal detection

After the payload change, a forced debug build succeeded with OMNeT++ 6.4.0
and INET 4.6.0. Boat-present and boat-absent Cmdenv run 0 samples each ran
3600 s with 0 s warm-up and inherited seeds 12345/12346. The present run
delivered 160 reports (n0=53, n1=65, n2=42); 159 carried valid sensor samples.
The absent run delivered 175 reports (n0=63, n1=61, n2=51); 173 carried valid
sensor samples. Both production-threshold samples calculated zero positive
detections because delivered readings were -61.9 dBm with 0 s signal-present
duration. The normal threshold is 10 nW and minimum duration is 500 ms.

A separate 120 s absent-case diagnostic used command-line-only terminal
overrides of 100 pW and 0 s to exercise the positive branch: it received 2
reports, 1 valid sensor sample, and calculated 1 positive detection. These
overrides were not saved in the INI. This verifies decoding and threshold
calculation, but does not claim a positive physical detection in the normal
scenario. The diagnostic log showed the first valid JANUS sample as nodeId=0
and data=46825472; the terminal decoded it to n0, -61.9 dBm, and 0 s.

### Fixed FDMA channel assignment

On 2026-11-30, the project was force-built with OMNeT++ 6.4.0 and INET 4.6.0,
then `ArcticSurveillanceBoatPresent`, run 0, was sampled in Cmdenv for 3600 s
with 0 s warm-up and the inherited seeds 12345/12346. All three source radios
started their first packets at t=0 on separate channels. The effective `.sca`
parameters show `radioMedium.listeningFilter=true` and matching source and
gateway center frequencies of 25 kHz, 3 kHz, and 500 Hz. The terminal received
160 reports: n0=53, n1=65, and n2=42. The receiver recorded 24 PHY-marked
packets and 146 application PER drops. This confirms network construction,
simultaneous channel operation, and report delivery for this short sample;
it is one seed/run only and does not validate adjacent-channel rejection or
real acoustic hardware behavior.

The channel enforcement follows the installed INET 4.6.0 source inspected on
2026-11-30: `RadioMedium.ned` documents `listeningFilter`,
`RadioMedium.cc::isReceptionPossible()` applies the filter, and
`NarrowbandReceiverBase::computeIsReceptionPossible()` requires matching
center frequency and sufficient listening bandwidth. Source files are under
`../inet-4.6.0/src/inet/physicallayer/wireless/common/medium/` and
`../inet-4.6.0/src/inet/physicallayer/wireless/common/base/packetlevel/`.

### Arctic frequency/link repair (historical profile)

OMNeT++ 6.4.0 / INET 4.6.0 build passed. Arctic boat-absent and boat-present
run 0 samples completed for 3600 s with seeds 12345/12346 and 0 s warm-up.
Effective `.sca` parameters confirm BPSK and matching source/gateway bitrate,
frequency, bandwidth, and thresholds for all three channels. With Arctic's
cylindrical spreading profile, the absent sample delivered 198 reports to the
terminal (n0=63, n1=84, n2=51); the present sample delivered 206 (n0=61,
n1=91, n2=54), including 84 positive detections. Gateway PER drops were 134
and 127; PHY error drops were zero. These samples exercise all three paths,
but do not calibrate real-ocean performance. The other scenarios' path-loss
factor and radio profiles are unchanged.

### Arctic low-frequency PHY sample

With the low-frequency fading profile, the debug build passed using OMNeT++
6.4.0 and INET 4.6.0. Cmdenv run 0 samples used 3600 s, seeds 12345/12346,
and 0 s warm-up. After the receiver signal-name repair, the boat-present sample
delivered 157 reports to the terminal (n0=59, n1=60, n2=38), including 51
positive detections. The receiver recorded 32 PHY-marked drops and 146
application PER drops. The n2 radio's BPSK bit-error
rate histogram had 98 upper-layer packets, mean 0.0391, and maximum 0.4125.
The boat-absent sample delivered 175 reports (n0=63, n1=61, n2=51), with zero
PHY-marked packets and 157 application PER drops. Zero in the absent sample is
consistent with no received frame being marked erroneous in that realization;
it does not mean the channel's failure modes are disabled.

The low-frequency variation is a model assumption, not a measured Arctic
fading distribution. The 10 dB standard deviation and 1800 s correlation time
are used to produce intermittent n2 decoding in these deterministic sample
runs. More runs and field calibration are pending. The custom fading applies
only at or below 1 kHz in Arctic; shared higher-frequency settings and the
AntiSubmarine/HarbourProtection INIs are unchanged. Qtenv inspection remains
pending.

AntiSubmarine and HarbourProtection boat-absent/present samples completed for
600 s, run 0, same seeds and warm-up. Terminal packet counts were 49/30 for
AntiSubmarine and 69/63 for HarbourProtection.

The common obstruction modules and schedule trace were built with OMNeT++
6.4.0 and INET 4.6.0. Boat-present runs for ArcticSurveillance, AntiSubmarine,
and HarbourProtection each constructed and completed 120 s at run 0 with the
shared seeds. ArcticSurveillance and AntiSubmarine ran at 120 s; Harbour ran
through 33,000 s, exercising the common route playback. ArcticSurveillance
recorded zero local detections in its short run; AntiSubmarine recorded 46
positive windows at mobile n6; HarbourProtection recorded positive windows at
batteries 0 and 1. These are short checks, not full-week results. The prior
one-week results in the shared verification record predate the common-module
move. Qtenv movement inspection remains pending.
