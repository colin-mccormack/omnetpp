# Network Simulation Specification Template

Copy this file into `docs/experiments/` only after confirming the fields with
the requester. Do not fill unknown fields with assumed defaults.

## Identity

- Experiment name and owner:
- Decision this experiment informs:
- Approval date and revision:
- OMNeT++ version:
- Dependencies and versions:

## Environment and execution

- Confirmed repository workspace: `~/default_workspace/workspace/omnetpp`
- Confirmed OMNeT++ baseline: `6.4.0` under WSL
- WSL distribution/version:
- OMNeT++ installation or container image:
- GUI path (WSLg/X server/etc.) and Qtenv launch procedure:
- Batch execution procedure, if applicable:

## Model

- Topology and node roles:
- Link/channel characteristics and units:
- Protocol stack and semantics:
- Traffic sources, destinations, timing, payload, and distributions:
- Fault, mobility, or environmental scenarios:
- Explicit exclusions:

## Experiment design

- Baseline configuration:
- Parameters to vary and valid ranges:
- Fixed parameters:
- RNG mapping and seed/run-number policy:
- Independent replications:
- Initialization and warm-up treatment:
- Stop condition:

## Metrics and acceptance criteria

| Metric | Source and trigger | Formula | Unit | Aggregation | Acceptance criterion |
| --- | --- | --- | --- | --- | --- |
| | | | | | |

## Verification and reporting

- Hand-checkable or deterministic validation scenario:
- Required Qtenv inspection:
- Required artifacts and retention duration:
- Performance target and baseline, if applicable:
- Official references (URL, version, section/API, access date):
- Known limitations and open questions:
