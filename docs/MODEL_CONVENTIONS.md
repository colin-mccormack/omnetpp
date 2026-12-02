# Model conventions

Use these conventions for new scenario work and consistency cleanups. Scenario
physics, topology, payload semantics, metrics, and result retention remain
scenario-specific unless an approved specification says otherwise.

## Source layout

- Keep implementation code under `src/<scenario>/<domain>/` and use the
  matching NED package for that directory.
- Put each standalone NED module in a file named for its module type. Keep its
  C++ implementation in the same domain folder; put terminal sinks in
  `terminal/` with matching `<Type>.ned` and `<Type>.cc` files.
- Include one `package.ned` in each NED package directory.
- Put code shared across scenarios under `src/common/`. Put code shared only
  within one scenario under that scenario's source tree.
- Keep network composition in `simulations/<Scenario>/*.ned`, scenario values
  and named variants in its `omnetpp.ini`, and experiment descriptions in
  `docs/`.

## C++ and NED style

- Use four spaces for indentation and no tabs.
- Put opening braces on a separate line for C++ classes and functions. Keep
  access labels indented by two spaces.
- Use descriptive names with units in parameter names or NED `@unit` metadata.
- Keep declarations, signal names, and statistics in the NED type file that
  corresponds to the C++ module.
- Give every non-generated `.cc` method a single-line Doxygen comment that
  states what the method does. Keep the description specific and concise; do
  not repeat the implementation line by line.

## INI and MSG comments

The current INI and MSG comments have been standardized by the user. Preserve
them verbatim in future edits. Change configuration values or message
definitions separately, without rewriting those comments.

## Shared configuration and experiments

- Keep settings identical across scenarios in `simulations/omnetpp.ini` and
  make intentional scenario differences explicit in their own INI.
- Keep the common RNG count and seed values in the shared INI. Record each
  scenario's local-to-global RNG mapping in its scenario documentation.
- Do not set a multi-run repetition count until the required number of
  independent replications has been specified. Record the selected run number
  and seeds for each result set.
- Keep scenario-specific result recording choices explicit and documented.

## Scenario documentation

Use [`SCENARIO_DOCUMENTATION_TEMPLATE.md`](SCENARIO_DOCUMENTATION_TEMPLATE.md)
for objective, environment, topology, behavior, metrics, variants, and
verification records. Include the exact configuration and run details needed
to reproduce a reported result.
