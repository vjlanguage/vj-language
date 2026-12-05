# C++ inline module semantic owners

The checked source program retains canonical declarations from the completed
semantic sessions. Export wrappers and inline modules resolve through their
contained declaration owners; source nominal authentication checks the original
declaration identity.

Current owners are `engine/cpp/include/vj/checked_source_program.hpp`,
`src/module/module_semantic_pack.cpp`, and
`tests/doctest/engine/source_nominal_ownership_test.cpp`. Historical
five-strategy workload and timing records in the former document are not
current application qualification.
