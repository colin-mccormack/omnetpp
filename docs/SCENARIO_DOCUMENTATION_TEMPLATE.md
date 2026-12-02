# <Scenario name>

## Objective

State the question this experiment supports and its scope.

## Environment and execution

Record the OMNeT++ and framework versions, required execution interface,
configuration name, run/repetition policy, RNG mapping, seeds, warm-up, stop
condition, and result retention location.

## Topology and behavior

Describe nodes, links, mobility, traffic, faults, units, and scenario-specific
parameters. Keep this section aligned with the named INI configuration.

## Metrics

For each metric, record its producer, collection boundary, formula, unit,
recorder, aggregation, and expected range or acceptance criterion. Distinguish
signals from derived metrics and identify raw files to retain.

## Configuration variants

List the baseline and each named variant. State only the parameters that
intentionally differ from the baseline.

## Verification record

Record exact build and run commands, run numbers, observed checks, result paths,
Qtenv status when relevant, source URLs for version-sensitive choices, and any
pending validation. Separate verified observations from assumptions.
