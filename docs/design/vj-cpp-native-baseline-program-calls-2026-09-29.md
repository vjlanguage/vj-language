# C++ Native Baseline program-call record

This is a historical program-call design for the retired Native Baseline
strategy. Its LLVM program model, C ABI, and product acceptance notes do not
describe the maintained component runtime; the referenced acquisition files
are unavailable.

Current checked direct calls are admitted by
`engine/cpp/include/vj/checked_component_program.hpp` and executed by
`ComponentJobFrames` or `ComponentBaselineCode`. Use current product-session
tests for caller, root, and fallback behavior.
