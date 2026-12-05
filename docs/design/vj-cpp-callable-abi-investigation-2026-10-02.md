# C++ callable ABI investigation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This investigation records the October 2026 callable-capability analysis and proposed shared ABI. The namespace declaration publication repair described there is implemented; the historical profiling archives are unavailable and provide no current CPU or acceptance evidence.

Current callable paths are owned by [`CheckedLinkedProgram`](../../engine/cpp/include/vj/checked_linked_program.hpp) for canonical function identity/index mapping, [`CheckedComponentProgram`](../../engine/cpp/include/vj/checked_component_program.hpp) for admitted call-site targets, [`ComponentJobScheduler`](../../engine/cpp/include/vj/component_job_scheduler.hpp) for managed calls and task scheduling, and [`ComponentNativeCallable`](../../engine/cpp/include/vj/component_native_callable.hpp) for checked native host leaves. Focused callable and scheduler cases live in the component scheduler doctests.

The old diagnostic counts, proposed ABI details, and five-policy gates are historical. Re-establish them on the current source, target, and workload before drawing present conclusions.
