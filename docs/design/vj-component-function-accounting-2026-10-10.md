# Coalesced function CPU accounting

`ComponentCostProfile` is optional diagnostic accounting. A `FunctionTurn`
coalesces consecutive work for one function during a serialized job turn; timed
phase totals may overlap function totals and must not be summed together. Untimed
CPU is represented separately from zero. Enabling the profile excludes the run
from performance scoring.

`component_cost_profile_test.cpp` covers deterministic timing, clock-read
counts, nested phases, function switching and owner behavior. The 2026 perturbation
percentages in the prior record are historical measurements of instrumented
acquisitions, not uninstrumented cost attribution or performance scores.
