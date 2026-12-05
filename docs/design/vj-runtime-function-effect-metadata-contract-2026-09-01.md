# Runtime Function-Effect Metadata (2026-09-01)

Historical implementation record. Effect vocabulary and conservative unknown
semantics are defined by `include/vj/function_effect.hpp`. Trusted standard
library classifications live in `src/semantic/*_function_effect_contracts.hpp`;
semantic propagation into symbols and IR is implemented in
`src/semantic/semantic_analyzer.cpp` and `src/ir/ir_builder.cpp`.

Current metadata coverage is checked by
`tests/integration/test_w15_midend_integration.cpp` and
`tests/unit/test_cpp20_runtime.cpp`. VM/native behavior gates for effect
diagnostics are under `scripts/checks/runtime/*_effect_vm_native.sh`. The
former per-export prose duplicated these source contracts and test references;
it did not define an independent runtime contract.
