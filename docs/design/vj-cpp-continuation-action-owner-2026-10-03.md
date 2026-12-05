# C++ compiled continuation action contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

The October 2026 record describes native continuation ABI version 3 and an action protocol. The recorded emitter/provider sources and acceptance archive are not available at their documented paths in the current checkout; treat its protocol tables and test counts as historical.

The current component runtime exposes scheduler-owned boundaries through [`ComponentJobFrames::Action`](../../engine/cpp/include/vj/component_job_frames.hpp), and native operations/invocations are represented by [`component_native_instruction.hpp`](../../engine/cpp/include/vj/component_native_instruction.hpp) and [`component_native_invocation.hpp`](../../engine/cpp/include/vj/component_native_invocation.hpp). The active call and suspension owners are summarized in the [architecture map](vj-current-architecture-2026-11-09.md). No current generated-continuation ABI claim is inferred from this record.
