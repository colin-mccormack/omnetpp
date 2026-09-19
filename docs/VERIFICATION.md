# OMNeT++ Verification Protocol

Use this checklist for every material simulation, configuration, analytics, or
performance change. Items marked pending must remain visible in the handoff.

## 1. Provenance

- [ ] Record the Git revision or working-tree state.
- [ ] Record OMNeT++ version, dependency/framework versions, OS/WSL details,
      container image/digest if used, and the execution interface.
- [ ] Record exact build, run, and analysis commands; for GUI work, record the
      reproducible Qtenv launch procedure.
- [ ] Cite version-matched official documentation for all version-sensitive
      semantics.
- [ ] Append the required AI change record to `AIUSE.md` with the local
      timestamp, model identifier, request summary, completed work, and
      verification/pending status.

## 2. Model validity

- [ ] Confirm NED type resolution and network construction complete without
      errors.
- [ ] Confirm parameter values and units match the approved specification.
- [ ] Exercise boundary, nominal, and invalid-input behavior appropriate to the
      changed component.
- [ ] Check event/message ownership, scheduling/cancellation, and lifecycle
      behavior where C++ module code changed.
- [ ] Inspect the model in Qtenv when GUI compatibility or visual topology is
      in scope; otherwise explicitly mark this as not applicable or pending.

## 3. Experiment reproducibility

- [ ] Name the INI configuration and identify its parent/baseline.
- [ ] Record RNG mapping, seeds, run numbers, repetition count, warm-up period,
      stop condition, and parameter ranges.
- [ ] Preserve the input configuration and raw results needed to reproduce the
      conclusion under the agreed retention policy.

## 4. Analytics correctness

- [ ] For every changed metric, document source signal/counter, trigger,
      formula, unit, recorder, aggregation, and expected range.
- [ ] Check that recorded results are nonempty, have expected units, and do not
      double-count.
- [ ] Compare a small deterministic or hand-checkable scenario with the
      expected result whenever feasible.

## 5. Optimization evidence (only for performance changes)

- [ ] Measure an unchanged baseline and candidate with the same inputs and seed
      policy.
- [ ] Record wall-clock time, result volume, and other agreed indicators.
- [ ] Compare correctness outputs and analytics against the baseline.
- [ ] Document environment noise, confidence/replication approach, limitations,
      and rollback instructions.

## Handoff record template

```text
Change:
Specification / decision:
Versions and environment:
Configuration(s), seed(s), run number(s):
Commands or Qtenv steps:
Official references:
Validation evidence:
Pending or not applicable checks:
Limitations / next clarification:
```
