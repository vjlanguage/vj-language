# C++ Task registry lifetime decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The selected component runtime keeps terminal Task results only while a Task
handle is reachable from its active root sources. This permits repeated awaits
and shared results while allowing unreachable terminal entries to be reclaimed.
The reachability rule is the semantic decision; source defines its mechanics.

## Current owners and coverage

- [`ComponentTaskStore`](../../engine/cpp/include/vj/component_task_store.hpp)
  owns Task states, canonical results, arena identity, slot generations, and
  reusable slots.
- [`ComponentCollection`](../../engine/cpp/include/vj/component_collection.hpp)
  traces Task handles with heap and closure roots, follows fulfilled Task
  results, and reclaims unmarked entries after tracing succeeds.
- [`component_task_store_test.cpp`](../../tests/doctest/engine/component_task_store_test.cpp)
  covers shared Task references, nested Task results, collection, stale handles
  after slot reuse, late resolvers, and allocation-failure behavior.

The 2026-10-01 diagnostic's 30,000-request RSS result and old scheduler/profile
walkthrough are historical; their acquisition files are not present here. They
are not current performance evidence. The linked tests establish only their
listed store and collector cases.
