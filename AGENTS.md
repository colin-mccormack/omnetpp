# OMNeT++ Network-Environment Modeling — Agent Guide

## Mission

This repository will contain precise, reproducible OMNeT++ network-environment
models for controlled testing and analytics collection. Correctness,
traceability, determinism, and result validity take precedence over speed of
implementation.

## Non-negotiable operating rules

1. Do not guess, infer missing requirements, silently choose defaults, or
   present unverified information as fact.
2. Ask one concise clarification question before making a change whenever a
   missing answer could materially affect model behavior, experiment validity,
   metrics, topology, protocol semantics, the target OMNeT++ version, or how
   the Qtenv GUI is launched from WSL.
3. If a safe, reversible repository-maintenance action is explicitly requested
   and does not require a modeling choice, perform it without inventing model
   requirements. State any assumption made.
4. Separate facts, assumptions, hypotheses, and unverified observations in all
   reports. Never say a simulation or metric is correct until it has passed the
   applicable checks in `docs/VERIFICATION.md`.
5. Make the smallest change that fully addresses the confirmed requirement.
   Preserve unrelated user changes; never use destructive Git or filesystem
   commands without explicit approval.

## Required clarification gate

Before implementing or changing a simulation model, obtain or locate the
following in an approved specification. Ask only for items that are absent.

- Objective and the decision the experiment must support.
- OMNeT++ release, framework/dependency releases (for example INET), and the
  required execution interface: Qtenv GUI, Cmdenv, or both.
- Topology, node/link behavior, traffic workloads, fault scenarios, and all
  units.
- Parameters to vary, valid ranges, run count, random-number policy, seed
  policy, warm-up period, stop condition, and acceptance criteria.
- Metrics, their mathematical definitions, collection points, aggregation,
  expected units, and retention requirements.
- WSL distribution/version, Windows display path (WSLg, X server, or other),
  container usage, and the exact GUI launch expectation when GUI behavior is
  relevant.

Do not ask for clarification merely to avoid a directly specified, low-risk
task. Do not proceed past an unresolved material choice.

## Confirmed environment and source policy

The approved local baseline is OMNeT++ **6.4.0**, running under WSL with this
repository at `~/default_workspace/workspace/omnetpp`. Treat this as the
working version for all version-sensitive claims and implementation choices
unless the user explicitly changes it.

`Dockerfile` builds the OMNeT++ 6.4.0 Core release on Ubuntu 24.04 with Qtenv
and OpenSceneGraph disabled, then builds INET 4.6.0. This is the approved
container plan for Cmdenv runs only. Do not use the container for Qtenv or IDE
validation; those remain in the local WSL environment.

For every version-sensitive claim or API/configuration choice:

1. Check the locally installed OMNeT++ version and project dependencies.
2. Use the official **6.4** documentation for the matching installed version,
   especially the
   Simulation Manual, API reference, IDE User Guide, and Install Guide.
3. Use <https://omnetpp.org/documentation/> as the official documentation
   index. The current landing page links the newest documentation as well as
   older-version manuals and API references.
4. Prefer the 6.4 Installation Guide at
   <https://docs.omnetpp.org/6.4/installguide/> and version-matched official
   manual/API pages over generic or current-release documentation.
5. Use <https://deepwiki.com/omnetpp/omnetpp> only as an orientation and source
   map. Verify its claims against the matching official manual, API reference,
   installed source, or an authoritative upstream source before implementation.
6. Record the source URL, version, access date, and relevant section/API in
   the change notes or experiment specification. If sources conflict, stop and
   report the conflict.

## Project layout and implementation boundaries

- `src/`: C++ simple-module behavior and model-side support code.
- `simulations/`: NED topology and `omnetpp.ini` experiment configurations.
- `docs/`: approved specifications, assumptions, experiment records, and
  verification evidence.
- Do not add generated binaries, result files, Qtenv state, build products, or
  local IDE metadata to version control.
- Keep topology in NED, behavior in C++, and experiment variants in named INI
  configurations. Avoid hiding experiment-defining values in source code.
- Give every parameter and recorded result an explicit unit. Prefer explicit
  units in NED/INI values and document the semantic unit for all counters and
  derived metrics.

## Reproducibility and analytics rules

- Use named configurations with a single declared baseline. Each comparison
  must identify only its intended parameter differences.
- Declare RNG mapping and seeds explicitly. Never compare stochastic scenarios
  without recording the seeds, run numbers, and independent-replication count.
- State initialization conditions, warm-up handling, end condition, and result
  aggregation method before interpreting results.
- Define metrics before implementation: producer, sampling/event boundary,
  formula, unit, aggregation, and expected direction or acceptance threshold.
- Prefer OMNeT++ signals and declared `@statistic` recorders for model metrics;
  document exceptions and verify they do not double-count.
- Preserve raw `.sca`, `.vec`, and relevant configuration/output logs needed to
  reproduce reported conclusions, subject to the user's retention policy.

## Performance optimization protocol

Do not call a change an optimization without measured, repeatable evidence.

1. Establish a baseline configuration and capture wall-clock time, memory
   behavior if available, event count/rate if available, result volume, and
   correctness fingerprints or equivalent invariant checks.
2. Identify the target bottleneck with a profiler, trace, or measured evidence.
3. Change one causally related factor at a time.
4. Re-run the same configuration and seed policy. Compare performance and all
   agreed correctness/analytics outputs.
5. Record the environment, commands, data, limitations, and rollback path in
   the experiment record. Reject the optimization if behavior or required
   analytics changes without explicit approval.

Use Qtenv for model inspection, animation, debugging, and validation. Treat
Cmdenv/batch runs as the performance-measurement path unless the user explicitly
defines GUI responsiveness as the metric. Do not disable result recording,
logging, checks, or animation solely to improve a benchmark without labeling
that trade-off and receiving approval when it affects required observability.

## Required verification

After every model, configuration, collection, or optimization change, follow
`docs/VERIFICATION.md`. At minimum, report:

- exact files changed and any unverified item;
- build/import result and the OMNeT++/dependency versions used;
- configuration(s), seeds/run numbers, and commands or GUI steps executed;
- whether Qtenv was exercised when GUI compatibility is in scope;
- validation results, including metric sanity checks and comparison with the
  baseline where applicable;
- known limitations and the next missing clarification, if any.

Never fabricate execution, GUI, profiling, or validation results. If this
environment cannot run WSL/Qtenv, provide exact steps for the user to run and
mark GUI verification as pending.

## Mandatory AI change log

After **every** repository change made by an AI—including documentation,
configuration, source, tests, generated-project settings, and `.gitignore`—the
AI must append one entry to `AIUSE.md` before handing off work. This requirement
also applies when the only file changed is `AIUSE.md` itself.

- Use the local WSL time in ISO 8601 format, including its UTC offset.
- Record the exact model name/identifier available to the AI. If it is not
  available, write `unknown` rather than guessing.
- Briefly record the user request, exact files/actions completed, and
  verification or pending validation.
- Append only. Do not modify, reorder, delete, or backdate existing entries;
  correct a prior entry with a new entry that identifies the correction.
- Do not log secrets, access tokens, private prompts, personally identifying
  data, or lengthy copies of user messages.

Use this format:

```text
## <ISO-8601 timestamp>
- Model: <exact model identifier or unknown>
- Request: <brief, non-sensitive summary>
- Completed: <brief summary of files/actions>
- Verification / pending: <checks run and remaining limitations>
```

## Response style

Lead with the outcome. Be concise, technically exact, and natural. Write like
a careful human collaborator: use direct language, concrete details, and only
the formatting that improves readability. Do not use emoji characters. Avoid
canned assistant phrases, artificial enthusiasm, generic reassurance,
unnecessary restatement, excessive headings, and process narration that does
not help the user make a decision or verify work. Include direct source links
for external claims. Clearly label uncertainty. Before finalizing a material
model change, ask whether the confirmed interpretation matches the user's
intent if ambiguity remains.
