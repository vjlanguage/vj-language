# Historical C++ strategy state-entry record

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

The October 2026 design described `ProgramInstance`-based authentication for
native strategy entry. That API is not present in the current C++ runtime; the
recorded five-strategy result is retained separately, with raw acquisition
unavailable in this checkout. Current checked execution-instance and layout
owners are [`checked_execution_instances.hpp`](../../engine/cpp/include/vj/checked_execution_instances.hpp)
and [`checked_value_layout.hpp`](../../engine/cpp/include/vj/checked_value_layout.hpp).
