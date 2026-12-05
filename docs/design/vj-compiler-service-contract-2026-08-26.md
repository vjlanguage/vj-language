# VJ compiler service

Historical development-service behavior is documented in this record. The
previously linked Stage 12.2 and VJBlog gate paths are absent from this checkout,
so their protocol, reuse counts and startup measurements are not current
qualification evidence. The remaining runtime execution-mode check is
`scripts/checks/runtime/check_vj_runtime_execution_modes.py`; it exercises
`compiler-service` readiness and shutdown as part of its declared check.

This historical service contract is not an agent instruction or a current
compiler/runtime architecture specification. Consult the executable check and
current source when changing service behavior.
