# Standard Library Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## `std.reflect`

`std.reflect` is a read-only, profile-aware view of compiler-owned metadata.
Use it for adapters, diagnostics, serializers, plugin boundaries, and tests;
typed APIs remain the normal application interface.

The public surface includes `typeOf`, type and function descriptors, fields,
methods, modules and exports, overload candidates and selection, `callByName`,
strict public construction, source/documentation queries, frame/local/capture
queries, and `functionCallCount` / `functionTotalTimeNs`.

`minimal` artifacts retain only the safe identity substrate; `standard` adds
signatures and structural metadata; `full` adds source, defaults,
documentation, frames, locals, captures, and profiler counters. Missing profile
data returns the documented empty/zero result. Reflection never evaluates
source, reads local files, exposes raw pointers, or bypasses visibility.

Example:

```vj
import reflect from "std.reflect";

let typeId = reflect.typeOf(value);
let fields = reflect.fieldCount(typeId);
let calls = reflect.functionCallCount(functionId);
```

See [API Reference](api-reference.md) and the
[introspection contract](../plan/vj-language-introspection-contract-2026-08-05.md).
