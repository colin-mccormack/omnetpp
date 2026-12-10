# Shared boat detection verification

## Latest full-duration runs

On 2026-12-09, the three boat-present configurations completed seven-day
Cmdenv runs with OMNeT++ 6.4.0 and INET 4.6.0. Each used run 0, seeds 12345
and 12346, and a 0 s warm-up.

| Scenario | Configuration | Reports accepted at terminal |
| --- | --- | ---: |
| AntiSubmarine | `AntiSubmarineBoatPresent` | 15,712 |
| ArcticSurveillance | `ArcticSurveillanceBoatPresent` | 41,357 |
| HarbourProtection | `HarbourFerryOneWeekBoatPresent` | 65,989 |

The `.sca`, `.vec`, `.vci`, terminal CSV, and console logs are under each
scenario's `results/one-week-cmdenv/` directory. Arctic's clean reproduction
is in `results/one-week-cmdenv/clean-reproduction-20261209/`. The run records
and exact commands are in `AIUSE.md` under the 2026-12-09 entries. These are
single-run observations, not estimates of detection accuracy or run-to-run
variability. No full-duration boat-absent run on the current configurations is
recorded.

The AntiSubmarine boat-present configuration uses its depth-adjusted route at
z = −50 m; the other boat-present configurations use the shared route. Their
paired absent configurations disable the obstruction.

## Environment and reproducibility

- OMNeT++ 6.4.0, build `260506-2cf25223fe`; INET 4.6.0; WSL2 kernel 6.18.58.1. No container was used.
- The shared INI declares two RNGs with seeds 12345 and 12346 and maps path-loss variation to RNG 1. Runs used run 0, 0 s warm-up, and each named configuration's 7-day stop time.
- The latest runs used the existing Debug executable. No build was run as part of the 2026-12-09 run request.
- AntiSubmarine's present case uses its −50 m route override. Its absent case disables the obstruction; a new full-duration absent run is still needed for a current pair.
