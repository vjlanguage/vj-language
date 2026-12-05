# C++ product execution owners

The maintained C++ product enters `ComponentProductSession` through
`cpp_product_runner.cpp` and obtains its checked program through
`cpp_product_compile.cpp`. Runtime source membership and legacy-owner exclusions
are enforced by `scripts/checks/product/check_vj_component_product_owner.py`.

Current execution owners are `CheckedComponentProgram`,
`ComponentBaselineCode`, `ComponentJobFrames`, `ComponentJobScheduler`, and
`ComponentJobPump`. The component CFG protocol is
`component_scalar_cfg_abi.h`. The legacy Cargo execution package remains a
separate owner.

Migration and performance measurements below this point in the former version
of this note are historical. They do not describe current implementation
coverage or product qualification. Consult source, maintained checks, and
workload-specific evidence for those claims.
